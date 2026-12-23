#include "screen.h"
#include <d3d9.h>
#include "iso.h"
#ifdef GAME_NV
#include "fose/GameSettings.h"
#include "fose_common/SafeWrite.h"
#endif

static int renderWidth, renderHeight;

bool GetWindowClientSize(int& OutWidth, int& OutHeight)
{
	RECT rect = {};
	if (!g_hwnd || !GetClientRect(g_hwnd, &rect) || rect.right <= 0 || rect.bottom <= 0) return false;
	OutWidth = rect.right;
	OutHeight = rect.bottom;
	return true;
}

bool GetGameClientRect(RECT& OutRect)
{
	int w, h;
	if (!GetWindowClientSize(w, h)) return false;
	OutRect = { 0, 0, w, h };
	return true;
}

bool GetCursorClientPos(POINT& OutPoint)
{
	return g_hwnd && GetCursorPos(&OutPoint) && ScreenToClient(g_hwnd, &OutPoint);
}

float ClientAspect()
{
	int w, h;
	if (GetWindowClientSize(w, h)) return (float)h / w;
	return renderWidth ? (float)renderHeight / renderWidth : .75f;
}

float MenuWidth(const RECT& InClient)
{
#ifdef GAME_NV
	int w = *(int*)0x0118947C, h = *(int*)0x01189480;
	if (w > 0 && h > 0) return 960.0f * w / h;
#endif
	return InClient.bottom > 0 ? 960.0f * InClient.right / InClient.bottom : 1280.0f;
}

float MenuScaleX()
{
	RECT client;
	return GetGameClientRect(client) ? MenuWidth(client) / client.right : 1.0f;
}

void UpdateRenderSize(IDirect3DDevice9* InDevice)
{
	D3DVIEWPORT9 view = {};
	if (FAILED(InDevice->GetViewport(&view)) || !view.Width || !view.Height) return;
	renderWidth = view.Width;
	renderHeight = view.Height;
}

void ClientToRender(float& InOutX, float& InOutY, int InWidth, int InHeight)
{
	int w, h;
	if (!GetWindowClientSize(w, h)) return;
	InOutX *= (float)(InWidth ? InWidth : renderWidth) / w;
	InOutY *= (float)(InHeight ? InHeight : renderHeight) / h;
}

#ifdef GAME_NV
static int windowWidth, windowHeight;

static int Dimension(const char* InPath, const char* InKey, int InDefault)
{
	int value = GetPrivateProfileIntA("Display", InKey, InDefault, InPath);
	return value > 0 && value <= 16384 ? value : InDefault;
}

static constexpr UInt32 kRendererInit = 0x004DA670;
static HWND renderChild;

void ResizeRenderChild(HWND InWindow)
{
	if (!renderChild || !IsChild(InWindow, renderChild)) return;
	RECT client = {};
	if (!GetClientRect(InWindow, &client) || client.right <= 0 || client.bottom <= 0) return;
	SetWindowPos(renderChild, nullptr, 0, 0, client.right, client.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
}

static int __cdecl InitWindowedRenderer(HWND InWindow, HINSTANCE InInstance)
{
	// FalloutPrefs has been read at this point. Renderer_Init copies these into its device parameters.
	Setting* full = (Setting*)0x011C77B4;
	Setting* width = (Setting*)0x011C73DC;
	Setting* height = (Setting*)0x011C718C;
	Log("display: overriding %dx%d fullscreen=%d with windowed %dx%d", width->data.i, height->data.i,
		full->data.i, windowWidth, windowHeight);
	full->data.i = 0;
	width->data.i = windowWidth;
	height->data.i = windowHeight;

	DWORD style = (GetWindowLongA(InWindow, GWL_STYLE) & ~WS_POPUP) | WS_OVERLAPPEDWINDOW;
	SetWindowLongA(InWindow, GWL_STYLE, style);
	int result = ((int (__cdecl*)(HWND, HINSTANCE))kRendererInit)(InWindow, InInstance);
	if (!result) return result;

	renderChild = *(HWND*)0x011C6FBC;
	RECT rect = { 0, 0, windowWidth, windowHeight };
	if (AdjustWindowRectEx(&rect, style, FALSE, GetWindowLongA(InWindow, GWL_EXSTYLE)))
	{
		SetWindowLongA(InWindow, GWL_STYLE, style | WS_VISIBLE);
		SetWindowPos(InWindow, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
			SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	}
	ResizeRenderChild(InWindow);
	GetClientRect(InWindow, &rect);
	Log("display: renderer %dx%d, client %ldx%ld, child %p", *(int*)0x0118947C, *(int*)0x01189480,
		rect.right, rect.bottom, renderChild);
	return result;
}

void ConfigureDisplay(const char* InPath)
{
	if (!GetPrivateProfileIntA("Display", "Windowed", 1, InPath)) return;
	windowWidth = Dimension(InPath, "WindowWidth", 800);
	windowHeight = Dimension(InPath, "WindowHeight", 600);

	// NVR detours TESMain_InitRenderer itself. Only redirect the call inside that function.
	for (UInt32 address = 0x0086D500; address + 5 <= 0x0086D580; ++address)
	{
		if (*(UInt8*)address != 0xE8) continue;
		if (address + 5 + *(UInt32*)(address + 1) != kRendererInit) continue;
		WriteRelCall(address, (UInt32)InitWindowedRenderer);
		FlushInstructionCache(GetCurrentProcess(), (void*)address, 5);
		Log("display: installed windowed renderer hook at %08lX", address);
		return;
	}
	Log("display: Renderer_Init call not found, preserving game settings");
}
#endif
