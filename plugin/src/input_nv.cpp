#define DIRECTINPUT_VERSION 0x0800
#include "input_nv.h"
#include <dinput.h>
#include <algorithm>
#include "iso.h"
#include "screen.h"
#include "mouse_state.h"
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")

namespace {
MouseState mouseState;
bool freePointer = true;

BOOL WINAPI Unclip(const RECT*) { return ClipCursor(nullptr); }
BOOL WINAPI KeepPosition(int InX, int InY)
{
	if (freePointer || !g_hwnd || GetForegroundWindow() != g_hwnd) return TRUE;
	return SetCursorPos(InX, InY);
}

BOOL WINAPI ReadPosition(POINT* OutPoint)
{
	if (!GetCursorPos(OutPoint)) return FALSE;
	if (!freePointer) return TRUE;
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
using ReleaseFn = ULONG (WINAPI*)(Mouse*);
using StateFn = HRESULT (WINAPI*)(Mouse*, DWORD, void*);
using DataFn = HRESULT (WINAPI*)(Mouse*, DWORD, DIDEVICEOBJECTDATA*, DWORD*, DWORD);
using CoopFn = HRESULT (WINAPI*)(Mouse*, HWND, DWORD);

struct MouseHooks
{
	void* methods[32];
	ReleaseFn release;
	StateFn state;
	DataFn data;
	CoopFn cooperative;
	bool ownBuffer;
};

bool AcceptMouse()
{
	if (!g_hwnd || GetForegroundWindow() != g_hwnd) return false;
	return !freePointer || PointerInsideGame();
}

LRESULT CALLBACK ChildInput(HWND InWindow, UINT InMessage, WPARAM InParam, LPARAM InData, UINT_PTR InId, DWORD_PTR)
{
	if (InMessage == WM_NCDESTROY) RemoveWindowSubclass(InWindow, ChildInput, InId);
	else RecordButton(InMessage, InParam);
	return DefSubclassProc(InWindow, InMessage, InParam, InData);
}

ULONG WINAPI ReleaseMouse(Mouse* InMouse)
{
	MouseHooks* hooks = *(MouseHooks**)InMouse;
	ULONG refs = hooks->release(InMouse);
	if (!refs) delete hooks;
	return refs;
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
	if (SUCCEEDED(result) && OutEvents && InOutCount)
		*InOutCount = mouseState.Events(OutEvents, InSize, *InOutCount, (InFlags & DIGDD_PEEK) != 0,
			freePointer, AcceptMouse(), GetTickCount());
	return result;
}

HRESULT WINAPI ReadState(Mouse* InMouse, DWORD InSize, void* OutData)
{
	MouseHooks* hooks = *(MouseHooks**)InMouse;
	if (hooks->ownBuffer)
	{
		DIDEVICEOBJECTDATA events[256];
		DWORD count = _countof(events);
		ReadEvents(InMouse, sizeof(events[0]), events, &count, 0);
	}
	HRESULT result = hooks->state(InMouse, InSize, OutData);
	if ((result == DIERR_INPUTLOST || result == DIERR_NOTACQUIRED) && GetForegroundWindow() == g_hwnd
		&& SUCCEEDED(InMouse->Acquire()))
		result = hooks->state(InMouse, InSize, OutData);
	if (FAILED(result) || !OutData || (InSize != sizeof(DIMOUSESTATE) && InSize != sizeof(DIMOUSESTATE2))) return result;
	mouseState.Poll(OutData, InSize, freePointer, AcceptMouse(), g_iso && !MenuMode());
	return result;
}
}

bool PointerInsideGame()
{
	RECT rect;
	POINT point;
	return GetForegroundWindow() == g_hwnd && GetGameClientRect(rect) && GetCursorClientPos(point) && PtInRect(&rect, point);
}

void ClearMouseInput()
{
	mouseState = MouseState{};
}

void SetFreePointer(bool InFree)
{
	if (freePointer == InFree) return;
	freePointer = InFree;
	ClearMouseInput();
	if (InFree) ClipCursor(nullptr);
	Log("input: %s", InFree ? "Windows pointer" : "relative mouse");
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
	HWND child = *(HWND*)0x011C6FBC;
	DWORD_PTR data;
	if (child && IsChild(g_hwnd, child) && !GetWindowSubclass(child, ChildInput, 1, &data))
		SetWindowSubclass(child, ChildInput, 1, 0);
	Mouse* mouse = *(Mouse**)(globals + 0x30);
	if (!mouse) return;
	void** table = *(void***)mouse;
	if (!table || table[9] == ReadState) return;
	ClearMouseInput();
	mouse->Unacquire();
	HRESULT result = mouse->SetCooperativeLevel(g_hwnd, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
	if (FAILED(result))
	{
		static HRESULT previous = S_OK;
		if (result != previous) Log("input: SetCooperativeLevel failed %08lX", result);
		previous = result;
		mouse->Acquire();
		return;
	}
	// Clone only the mouse vtable. DirectInput may share it with the keyboard.
	MouseHooks* hooks = new MouseHooks{};
	memcpy(hooks->methods, table, sizeof(hooks->methods));
	hooks->release = (ReleaseFn)table[2];
	hooks->state = (StateFn)table[9];
	hooks->data = (DataFn)table[10];
	hooks->cooperative = (CoopFn)table[13];
	hooks->methods[2] = (void*)ReleaseMouse;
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
	result = mouse->Acquire();
	Log("input: nonexclusive mouse, buffered %d, acquire %08lX", hooks->ownBuffer, result);
}

void RecordButton(UINT InMessage, WPARAM InParam)
{
	unsigned index;
	switch (InMessage)
	{
	case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: index = 0; break;
	case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: index = 1; break;
	case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: index = 2; break;
	case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: index = GET_XBUTTON_WPARAM(InParam) == XBUTTON1 ? 3 : 4; break;
	default: return;
	}
	if (AcceptMouse()) mouseState.Press(index, GetTickCount());
}

bool MouseButtonDown(int InButton)
{
	if (!AcceptMouse()) return false;
	return (GetAsyncKeyState(InButton) & 0x8000) || mouseState.Held(InButton == VK_LBUTTON ? 0 : 1, GetTickCount());
}
