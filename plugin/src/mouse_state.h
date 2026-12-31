#pragma once
#include <windows.h>
#include <dinput.h>
#include <cstring>

struct MouseState
{
	bool pending[8] = {};
	bool previous[8] = {};
	DWORD holdUntil[8] = {};

	void Press(unsigned InButton, DWORD InTime)
	{
		if (InButton >= 8) return;
		pending[InButton] = true;
		holdUntil[InButton] = InTime + 32;
	}

	bool Held(unsigned InButton, DWORD InTime) const
	{
		return InButton < 8 && holdUntil[InButton] && (LONG)(holdUntil[InButton] - InTime) > 0;
	}

	void Poll(void* InOutData, DWORD InSize, bool InFree, bool InInside, bool InClassicGameplay = false)
	{
		if (InSize != sizeof(DIMOUSESTATE) && InSize != sizeof(DIMOUSESTATE2)) return;
		DIMOUSESTATE* state = (DIMOUSESTATE*)InOutData;
		if (InFree) state->lX = state->lY = 0;
		if (!InInside) state->lZ = 0;
		BYTE* buttons = (BYTE*)InOutData + DIMOFS_BUTTON0;
		for (unsigned i = 0; i < InSize - DIMOFS_BUTTON0; ++i)
		{
			// A click wholly between polls needs one down sample, then a real release.
			if (!InInside) buttons[i] = 0;
			// xNVSE already filtered Attack and Aim and applied intentional TapControl presses.
			// Keep its sample for gameplay. Classic reads short clicks separately through Held().
			else if (pending[i] && !previous[i] && !(InClassicGameplay && i < 2)) buttons[i] |= 0x80;
			previous[i] = (buttons[i] & 0x80) != 0;
			pending[i] = false;
		}
	}

	DWORD Events(void* InOutEvents, DWORD InSize, DWORD InCount, bool InPeek, bool InFree, bool InInside, DWORD InTime)
	{
		if (!InOutEvents || InSize < sizeof(DIDEVICEOBJECTDATA_DX3)) return InCount;
		BYTE* events = (BYTE*)InOutEvents;
		DWORD kept = 0;
		for (DWORD i = 0; i < InCount; ++i)
		{
			BYTE* entry = events + i * InSize;
			const DIDEVICEOBJECTDATA_DX3* event = (const DIDEVICEOBJECTDATA_DX3*)entry;
			if (!InInside || (InFree && (event->dwOfs == DIMOFS_X || event->dwOfs == DIMOFS_Y))) continue;
			if (!InPeek && (event->dwData & 0x80)) Press(event->dwOfs - DIMOFS_BUTTON0, InTime);
			if (i != kept) memcpy(events + kept * InSize, entry, InSize);
			++kept;
		}
		return kept;
	}
};
