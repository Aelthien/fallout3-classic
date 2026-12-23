#pragma once
#include <windows.h>

void InstallWindowInput(bool InKeepActive);
void UpdateMouseDevice();
void RecordButton(UINT InMessage, WPARAM InParam);
bool MouseButtonDown(int InButton);
