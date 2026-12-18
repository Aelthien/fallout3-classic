// Write watch: reports which code writes to a memory range. A reverse-engineering aid,
// used from autoexec "!" commands; nothing in normal play calls it.
#pragma once

void Log(const char* fmt, ...);	// main.cpp

void WatchAdd(const void* begin, UInt32 length, const char* label);	// before WatchStart
void WatchStart();
void WatchStop();				// logs every writer: code address, offset in the range, hit count
bool WatchHandle(EXCEPTION_POINTERS* e);	// call first in the vectored handler; true = continue execution
