#pragma once
#include <windows.h>
struct IDirect3DDevice9;

bool GetWindowClientSize(int& OutWidth, int& OutHeight);
bool GetGameClientRect(RECT& OutRect);
bool GetCursorClientPos(POINT& OutPoint);
float ClientAspect();
void UpdateRenderSize(IDirect3DDevice9* InDevice);
void ClientToRender(float& InOutX, float& InOutY, int InWidth, int InHeight);
#ifdef GAME_NV
void ConfigureDisplay(const char* InPath);
void ResizeRenderChild(HWND InWindow);
#endif
