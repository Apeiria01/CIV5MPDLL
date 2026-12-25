// lk_hung.h - the freeze guard of shell_composite.dll's exact lockstep wait (VP64 ticket 0997, carried over).
//
// A whole-machine freeze (a system sleep, Modern Standby's suspension of desktop apps, a debugger break of both
// processes) stops the server and the composite alike while QPC runs on. Before 0997 the wait compared the server's
// heartbeat age, counted from the heartbeat itself, with lockstep_hung_ms on its first check after the thaw, before the
// server's render thread (the heartbeat's only writer) had run once: a 60-s freeze ended the game at once.
// Now:
//   - the heartbeat's age is counted from the later of the heartbeat and the wait's start (AgeFrom), so a heartbeat that
//     was already old when the wait began gets a full lockstep_hung_ms of waiting; a server that really hangs is still
//     ended after lockstep_hung_ms of waiting, as every lockstep frame waits;
//   - a gap between two passes of the wait longer than kFreezeGapMs (a pass is at most a few ms after the last one) is a
//     freeze inside the wait: the wait's clocks (its start, its last progress) move past it;
//   - the main thread's clock reads (each Present, each poll of the section) mark a thaw the same way, and the stale
//     rules count a heartbeat's age from the later of the heartbeat and the last thaw (AgeFrom).
// A long EXE frame (a load) also leaves a gap: the stale rules then wait their own limit again after it, a delay, never
// a false verdict.
// Header-only and free of Windows types.
// Upstream's lkhung::Wait and HeldStepMs are not carried: they also hold ticket 0922's busy rule (a server whose block
// says busy may take longer to draw), which this shell predates; the exact wait keeps its own loop and takes only the
// freeze rules here.
#pragma once
#include <stdint.h>

namespace lkhung
{
enum { READY = 0, DEAD = 1, HUNG_HB = 2, HUNG_NOPROG = 3, GOING = -1 };

// A gap between two clock reads of one thread longer than this is a freeze (that thread was not run): not counted
const int kFreezeGapMs = 1000;

inline int64_t MsTicks(int64_t ms, int64_t freq) { return ms * freq / 1000; }

// The heartbeat's age counted from the later of the heartbeat and `from` (the wait's start, the last thaw)
inline int64_t AgeFrom(int64_t now, int64_t hb, int64_t from) { return now - (hb > from ? hb : from); }

// The thaws of one thread's clock reads
struct Thaw
{
	int64_t prev;        // the last read (0: none yet)
	int64_t at;          // the last thaw (0: none)
	int64_t count;
	double lastGapMs;
	// A clock read: true when the gap since the last read was longer than kFreezeGapMs (then at = now)
	bool Note(int64_t now, int64_t freq)
	{
		const bool t = prev && freq > 0 && now - prev > MsTicks(kFreezeGapMs, freq);
		if (t) { at = now; count++; lastGapMs = (double)(now - prev) * 1000.0 / (double)freq; }
		prev = now;
		return t;
	}
};
}  // namespace lkhung
