#include "watch.h"

// How it works: the pages holding the ranges are made read-only. A write faults; the handler
// records the writer, makes the page writable, single-steps that one instruction, and
// protects the page again. Slow for busy pages, so keep watches to a few seconds.
// Limit: a write made by the kernel on the game's behalf (file read into the page) fails
// instead of faulting. Fine for scene-graph objects.

namespace {

struct Range { UInt32 lo, hi; const char* label; };
struct Hit { UInt32 eip, offset, count; int range; };

Range g_ranges[8];
int g_numRanges = 0;
UInt32 g_pages[16];
int g_numPages = 0;
Hit g_hits[128];
int g_numHits = 0;
volatile bool g_active = false;
DWORD g_tls = TLS_OUT_OF_INDEXES;

void Protect(UInt32 page, DWORD protection)
{
	DWORD old;
	VirtualProtect((void*)page, 0x1000, protection, &old);
}

bool IsWatchedPage(UInt32 page)
{
	for (int i = 0; i < g_numPages; ++i)
		if (g_pages[i] == page) return true;
	return false;
}

}

void WatchAdd(const void* begin, UInt32 length, const char* label)
{
	if (g_active || g_numRanges == 8) return;
	if (g_numRanges == 0) g_numPages = 0;	// pages of the previous watch stay listed until here
	Range r = { (UInt32)begin, (UInt32)begin + length, label };
	g_ranges[g_numRanges++] = r;
	for (UInt32 page = r.lo & ~0xFFFu; page < r.hi; page += 0x1000)
		if (!IsWatchedPage(page) && g_numPages < 16)
			g_pages[g_numPages++] = page;
}

void WatchStart()
{
	if (g_tls == TLS_OUT_OF_INDEXES) g_tls = TlsAlloc();
	g_numHits = 0;
	g_active = true;
	for (int i = 0; i < g_numPages; ++i) Protect(g_pages[i], PAGE_READONLY);
}

void WatchStop()
{
	if (!g_active) return;
	g_active = false;
	for (int i = 0; i < g_numPages; ++i) Protect(g_pages[i], PAGE_READWRITE);
	Log("write watch: %d writer(s)", g_numHits);
	for (int i = 0; i < g_numHits; ++i)
		Log("  %08lX wrote %s+%02lX  x%lu", g_hits[i].eip, g_ranges[g_hits[i].range].label,
			g_hits[i].offset, g_hits[i].count);
	g_numRanges = 0;
}

bool WatchHandle(EXCEPTION_POINTERS* e)
{
	if (g_tls == TLS_OUT_OF_INDEXES) return false;
	const EXCEPTION_RECORD* r = e->ExceptionRecord;

	if (r->ExceptionCode == EXCEPTION_SINGLE_STEP)
	{
		UInt32 page = (UInt32)TlsGetValue(g_tls);
		if (!page) return false;
		TlsSetValue(g_tls, nullptr);
		if (g_active) Protect(page, PAGE_READONLY);
		return true;
	}
	if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->ExceptionInformation[0] != 1)
		return false;

	UInt32 address = (UInt32)r->ExceptionInformation[1];
	UInt32 page = address & ~0xFFFu;
	if (!IsWatchedPage(page)) return false;
	if (!g_active) return true;	// faulted just as the watch stopped; the page is writable again

	for (int i = 0; i < g_numRanges; ++i)
	{
		if (address < g_ranges[i].lo || address >= g_ranges[i].hi) continue;
		UInt32 eip = (UInt32)r->ExceptionAddress;
		UInt32 offset = address - g_ranges[i].lo;
		int h = 0;
		while (h < g_numHits && !(g_hits[h].eip == eip && g_hits[h].range == i)) ++h;
		if (h < g_numHits) ++g_hits[h].count;
		else if (g_numHits < 128) { Hit hit = { eip, offset, 1, i }; g_hits[g_numHits++] = hit; }
		break;
	}
	Protect(page, PAGE_READWRITE);
	TlsSetValue(g_tls, (void*)page);
	e->ContextRecord->EFlags |= 0x100;	// trap flag: fault again after this one instruction
	return true;
}
