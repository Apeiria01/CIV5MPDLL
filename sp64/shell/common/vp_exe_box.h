// vp_exe_box.h - the EXE's modal boxes (VP64 ticket 5109, carried over): the writer of VPShellExeBox (shell_shared.h)
// for the proxy, and the reader and a clock's pause for the server. Header only; no allocation, no logging (each side
// logs with its own logger). Builds with the proxy's toolchain (clang-cl -m32, VC9 headers) and the server's (x64).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <string.h>
#include "shell_shared.h"

// ---- writer (the proxy's watch thread: the block's one producer) -----------------------------------------------------
// The whole block (all but seq, taken from src) under the seqlock: seq odd, the fields, seq even. 0 is never written
// again once the block was written (0 = never written).
inline void VpExeBoxWrite(VPShellExeBox* dst, const VPShellExeBox& src)
{
	uint32_t s = dst->seq;
	if (s & 1u) s++;   // one producer: never odd here; a torn start (a crash mid-write) is repaired
	InterlockedExchange((volatile LONG*)&dst->seq, (LONG)(s + 1u));
	MemoryBarrier();
	memcpy((char*)dst + sizeof(uint32_t), (const char*)&src + sizeof(uint32_t), sizeof(VPShellExeBox) - sizeof(uint32_t));
	MemoryBarrier();
	uint32_t e = s + 2u;
	if (e == 0) e = 2u;
	InterlockedExchange((volatile LONG*)&dst->seq, (LONG)e);
}

// ---- reader ---------------------------------------------------------------------------------------------------------
// A stable copy: 1; 0 when there is no block, it was never written or has another version; -1 when it stayed torn over
// 16 tries (a write in progress: the caller keeps its state and reads again at its next step).
inline int VpExeBoxReadEx(const VPShellExeBox* b, VPShellExeBox& out)
{
	if (!b) return 0;
	for (int i = 0; i < 16; ++i)
	{
		const uint32_t s1 = b->seq;
		if (s1 == 0) return 0;
		if (s1 & 1u)
		{
			YieldProcessor();
			continue;
		}
		MemoryBarrier();
		memcpy(&out, (const void*)b, sizeof(out));
		MemoryBarrier();
		if (b->seq != s1) continue;
		return out.version == SP64SHELL_EXEBOX_VERSION ? 1 : 0;
	}
	return -1;
}
inline bool VpExeBoxRead(const VPShellExeBox* b, VPShellExeBox& out) { return VpExeBoxReadEx(b, out) == 1; }

// The EXE's box time in ms up to nowMs: every closed box plus the open one. nowMs and the block's QPC values on one
// scale: msPerTick = 1000 / the QPC frequency, nowMs = QPC * msPerTick (the server's QpcToMs). An open box of a stale
// block (watchQpc older than SP64EXEBOX_STALE_MS: the watch stopped) counts only up to watchQpc.
inline double VpExeBoxTotalMs(const VPShellExeBox& s, double nowMs, double msPerTick)
{
	double t = (double)s.closedTicks * msPerTick;
	if (s.open && s.openQpc > 0)
	{
		const double watch = (double)s.watchQpc * msPerTick;
		const double end = nowMs - watch > (double)SP64EXEBOX_STALE_MS ? watch : nowMs;
		const double from = (double)s.openQpc * msPerTick;
		if (end > from) t += end - from;
	}
	return t < 0 ? 0 : t;
}

// ---- one clock's pause ----------------------------------------------------------------------------------------------
// A clock steps from its previous step to nowMs (stepMs long) and asks Take how much of that step the EXE spent in a
// box: the growth of VpExeBoxTotalMs since the clock's previous step, at most stepMs. The first Take after Reset sets
// the base (nothing is left out of a time the clock did not count). events: kBegan when a box starts being left out
// (title, boxNo set), kEnded when it is gone (episodeMs = the time left out for it); both in one step for a box that
// came and went between two steps. A missing block (or one never written, of another version) leaves nothing out and
// ends a running episode; a torn read (the writer mid-write) leaves this step out of nothing and changes no state.
// tornReads counts those steps.
struct VpExeBoxPause
{
	enum { kBegan = 1, kEnded = 2 };
	double baseMs;        // the box total at the previous Take (-1: none yet)
	double episodeMs;     // left out during the current (or the just ended) box
	double totalMs;       // left out since Reset
	unsigned episodes;    // boxes that ended while the clock ran
	unsigned boxNo;       // the block's box count when the current episode began
	unsigned tornReads;   // steps whose read stayed torn (no state changed)
	int inBox;
	char title[SP64EXEBOX_TITLE_BYTES];

	VpExeBoxPause() { Reset(); }
	void Reset()
	{
		memset(this, 0, sizeof(*this));
		baseMs = -1;
	}
	double Take(const VPShellExeBox* blk, double nowMs, double msPerTick, double stepMs, int* events)
	{
		int ev = 0;
		VPShellExeBox s;
		const int r = VpExeBoxReadEx(blk, s);
		if (r < 0)
		{
			tornReads++;
			if (events) *events = 0;
			return 0;
		}
		if (r == 0)
		{
			if (inBox)
			{
				inBox = 0;
				episodes++;
				ev |= kEnded;
			}
			baseMs = -1;
			if (events) *events = ev;
			return 0;
		}
		const double total = VpExeBoxTotalMs(s, nowMs, msPerTick);
		double b = 0;
		if (baseMs >= 0)
		{
			b = total - baseMs;
			if (b > stepMs) b = stepMs;
			if (b < 0) b = 0;
		}
		baseMs = total;
		const bool up = s.open != 0;
		if (!inBox && (up || b > 0))
		{
			inBox = 1;
			episodeMs = 0;
			boxNo = s.boxes;
			memcpy(title, s.title, sizeof(title));
			title[sizeof(title) - 1] = 0;
			ev |= kBegan;
		}
		if (inBox) episodeMs += b;
		totalMs += b;
		if (inBox && !up)
		{
			inBox = 0;
			episodes++;
			ev |= kEnded;
		}
		if (events) *events = ev;
		return b;
	}
};
