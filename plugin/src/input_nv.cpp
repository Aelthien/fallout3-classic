#define DIRECTINPUT_VERSION 0x0800
#include "input_nv.h"
#include <dinput.h>
#include <algorithm>
#include "iso.h"
#include "screen.h"

namespace {
BOOL WINAPI Unclip(const RECT*) { return ClipCursor(nullptr); }
BOOL WINAPI KeepPosition(int, int) { return TRUE; }

BOOL WINAPI ReadPosition(POINT* OutPoint)
{
	if (!GetCursorPos(OutPoint)) return FALSE;
	RECT rect;
	if (!GetGameClientRect(rect) || !ScreenToClient(g_hwnd, OutPoint)) return TRUE;
	OutPoint->x = std::clamp(OutPoint->x, 0L, rect.right - 1);
	OutPoint->y = std::clamp(OutPoint->y, 0L, rect.bottom - 1);
	return ClientToScreen(g_hwnd, OutPoint);
}

void HookCursorImports()
{
	BYTE* base = (BYTE*)GetModuleHandle(nullptr);
	IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
	DWORD offset = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
	if (!offset) return;
	for (IMAGE_IMPORT_DESCRIPTOR* lib = (IMAGE_IMPORT_DESCRIPTOR*)(base + offset); lib->Name; ++lib)
	{
		if (_stricmp((char*)base + lib->Name, "user32.dll") || !lib->OriginalFirstThunk) continue;
		IMAGE_THUNK_DATA* names = (IMAGE_THUNK_DATA*)(base + lib->OriginalFirstThunk);
		IMAGE_THUNK_DATA* slot = (IMAGE_THUNK_DATA*)(base + lib->FirstThunk);
		for (; names->u1.AddressOfData; ++names, ++slot)
		{
			if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
			const char* name = (char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name;
			DWORD target = 0;
			if (!strcmp(name, "ClipCursor")) target = (DWORD)Unclip;
			if (!strcmp(name, "SetCursorPos")) target = (DWORD)KeepPosition;
			if (!strcmp(name, "GetCursorPos")) target = (DWORD)ReadPosition;
			DWORD old;
			if (!target || !VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) continue;
			slot->u1.Function = target;
			VirtualProtect(slot, sizeof(*slot), old, &old);
		}
	}
}

using Mouse = IDirectInputDevice8A;
using StateFn = HRESULT (WINAPI*)(Mouse*, DWORD, void*);
using DataFn = HRESULT (WINAPI*)(Mouse*, DWORD, DIDEVICEOBJECTDATA*, DWORD*, DWORD);
using CoopFn = HRESULT (WINAPI*)(Mouse*, HWND, DWORD);

struct MouseHooks
{
	void* methods[32];
	StateFn state;
	DataFn data;
	CoopFn cooperative;
	bool ownBuffer;
};

DWORD holdUntil[8];
bool pending[8];

void Press(unsigned InButton)
{
	if (InButton >= 8 || GetForegroundWindow() != g_hwnd) return;
	holdUntil[InButton] = GetTickCount() + 32;
	pending[InButton] = true;
}

bool Held(unsigned InButton)
{
	return holdUntil[InButton] && (LONG)(holdUntil[InButton] - GetTickCount()) > 0;
}

HRESULT WINAPI Cooperative(Mouse* InMouse, HWND InWindow, DWORD)
{
	MouseHooks* hooks = *(MouseHooks**)InMouse;
	return hooks->cooperative(InMouse, InWindow, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
}

HRESULT WINAPI ReadEvents(Mouse* InMouse, DWORD InSize, DIDEVICEOBJECTDATA* OutEvents, DWORD* InOutCount, DWORD InFlags)
{
	MouseHooks* hooks = *(MouseHooks**)InMouse;
	HRESULT result = hooks->data(InMouse, InSize, OutEvents, InOutCount, InFlags);
	if (FAILED(result) || !OutEvents || !InOutCount || InSize < 16 || (InFlags & DIGDD_PEEK)) return result;
	for (DWORD i = 0; i < *InOutCount; ++i)
	{
		DIDEVICEOBJECTDATA* event = (DIDEVICEOBJECTDATA*)((BYTE*)OutEvents + i * InSize);
		if (event->dwData & 0x80) Press(event->dwOfs - DIMOFS_BUTTON0);
	}
	return result;
}

HRESULT WINAPI ReadState(Mouse* InMouse, DWORD InSize, void* OutData)
{
	MouseHooks* hooks = *(MouseHooks**)InMouse;
	if (hooks->ownBuffer)
	{
		DIDEVICEOBJECTDATA events[64];
		DWORD count = 64;
		ReadEvents(InMouse, sizeof(events[0]), events, &count, 0);
	}
	HRESULT result = hooks->state(InMouse, InSize, OutData);
	if (FAILED(result) || !OutData || (InSize != sizeof(DIMOUSESTATE) && InSize != sizeof(DIMOUSESTATE2))) return result;
	BYTE* buttons = ((DIMOUSESTATE2*)OutData)->rgbButtons;
	for (unsigned i = 0; i < InSize - DIMOFS_BUTTON0; ++i)
	{
		if (GetForegroundWindow() == g_hwnd && (pending[i] || Held(i))) buttons[i] |= 0x80;
		pending[i] = false;
	}
	return result;
}
}

void InstallWindowInput(bool InKeepActive)
{
	HookCursorImports();
	ClipCursor(nullptr);
	if (!InKeepActive) return;
	*(DWORD*)0x011DEEDC = 1;
	// The window filter consumes deactivation before WinProc. Leave NVR's patch intact.
	if (*(WORD*)0x0086A170 == 0x9090) Log("input: NVR pause patch already active");
}

void UpdateMouseDevice()
{
	BYTE* globals = *(BYTE**)0x011F35CC;
	if (!globals || !g_hwnd) return;
	Mouse* mouse = *(Mouse**)(globals + 0x30);
	if (!mouse) return;
	void** table = *(void***)mouse;
	if (table[9] == ReadState) return;
	mouse->Unacquire();
	HRESULT result = mouse->SetCooperativeLevel(g_hwnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
	if (FAILED(result))
	{
		mouse->Acquire();
		return;
	}
	// Clone only the mouse vtable. DirectInput may share it with the keyboard.
	MouseHooks* hooks = new MouseHooks{};
	memcpy(hooks->methods, table, sizeof(hooks->methods));
	hooks->state = (StateFn)table[9];
	hooks->data = (DataFn)table[10];
	hooks->cooperative = (CoopFn)table[13];
	hooks->methods[9] = (void*)ReadState;
	hooks->methods[10] = (void*)ReadEvents;
	hooks->methods[13] = (void*)Cooperative;
	DIPROPDWORD buffer = { { sizeof(buffer), sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, 0 };
	if (SUCCEEDED(mouse->GetProperty(DIPROP_BUFFERSIZE, &buffer.diph)) && !buffer.dwData)
	{
		buffer.dwData = 256;
		hooks->ownBuffer = SUCCEEDED(mouse->SetProperty(DIPROP_BUFFERSIZE, &buffer.diph));
	}
	*(MouseHooks**)mouse = hooks;
	Log("input: nonexclusive mouse, buffered %d, acquire %08lX", hooks->ownBuffer, mouse->Acquire());
}

void RecordButton(UINT InMessage, WPARAM InParam)
{
	if (InMessage == WM_LBUTTONDOWN) Press(0);
	if (InMessage == WM_RBUTTONDOWN) Press(1);
	if (InMessage == WM_MBUTTONDOWN) Press(2);
	if (InMessage == WM_XBUTTONDOWN) Press(GET_XBUTTON_WPARAM(InParam) == XBUTTON1 ? 3 : 4);
}

bool MouseButtonDown(int InButton)
{
	return GetForegroundWindow() == g_hwnd && ((GetAsyncKeyState(InButton) & 0x8000) || Held(InButton == VK_LBUTTON ? 0 : 1));
}
