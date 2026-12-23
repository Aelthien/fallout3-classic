#pragma once
#include <windows.h>

void InstallWindowInput(bool InKeepActive);
void UpdateMouseDevice();
void SetFreePointer(bool InFree);
void ClearMouseInput();
bool PointerInsideGame();
void RecordButton(UINT InMessage, WPARAM InParam);
bool MouseButtonDown(int InButton);
