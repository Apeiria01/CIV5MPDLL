// proxy_miles_guard.h - the Miles Ogg plug-in's failed stream open no longer crashes the game (VP64 ticket 5352, fork
// #66, K67; carried over to SP64). Hand-written.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The game's music and its leader music are Ogg Vorbis files, decoded by Miles' plug-in <game>\Miles\win32\mssogg.asi
// (the local install's copy imports mss32.dll!_AIL_mem_alloc_lock@4; checked 2026-12-10). Its stream open allocates a
// small decoder context through mss32's AIL_mem_alloc_lock and does not clear it; when the next step of the open fails
// (the 64 KiB read buffer cannot be allocated, or the first read of the file returns nothing), the open closes the
// half-made stream, and the close follows the context's uninitialised first word as a pointer (fork #66: the word was 8,
// the read at 0x000000DC, mssogg.asi+0x6575). The stock EXE has the same fault.
//
// This module points the plug-in's own import slot of mss32.dll!_AIL_mem_alloc_lock@4 at a wrapper that calls the
// previous function and fills the block it returns with zeros (a data write into the plug-in's import table, found by
// name; no code byte of the EXE or of any Miles module is read or written). With the context cleared, the close of a
// failed open sees no decoder and only frees: the open fails cleanly (that track is not played) and the game goes on.
// A failed allocation is also counted, and the first ones are logged LOUD with the EXE's address space at that moment,
// so that a player's report says whether the 32-bit EXE ran out of memory. The wrapper also writes the address space at
// most once per kSampleMs when Miles allocates (a stream open: about one per music track), a time series of the EXE's
// memory in sp64proxy.log without a thread of its own.
//
// Always on in a mode=on start (as VP64's queue guard and its unit-flags guard: it changes nothing but the crash; there
// is no key for it). mode=off installs nothing.
//
// Lifetime: Install from proxy_rt.cpp's DllGetGameContext, on the EXE's main thread, after the front end's audio
// start-up has loaded the plug-ins. OnUnload (DLL_PROCESS_DETACH, loader lock) gives the slot back if it still holds
// the wrapper, then waits (bounded) until no call is inside the wrapper (the slot is given back first: a call that
// already read it may still be inside, and it must find this image mapped), and returns the counters line.
#pragma once
#include <windows.h>
#include <stddef.h>

namespace ProxyMilesGuard
{
// The plug-in and the import this module guards.
extern const char kModule[];        // "mssogg.asi"
extern const char kImportDll[];     // "mss32.dll"
extern const char kImportName[];    // "_AIL_mem_alloc_lock@4"
const int kLoudFailures = 3;        // failed allocations logged one by one; the rest are counted
const DWORD kDrainMs = 1000;        // OnUnload's longest wait for calls still inside the wrapper
const DWORD kSampleMs = 300000;     // the address-space line at a stream open: at most one per 5 minutes

typedef void*(WINAPI* AllocFn)(DWORD bytes);  // mss32's AIL_mem_alloc_lock (stdcall, one argument)

// ---- the product -----------------------------------------------------------------------------------------------
// From DllGetGameContext (mode=on, the EXE's main thread): finds the plug-in among the loaded modules and installs the
// wrapper; one log line. A second call in one image does nothing.
void Install();
// From DetachOnUnload (loader lock; logs nothing). Fills `line` with the counters line and returns true when the
// wrapper was installed.
bool OnUnload(char* line, size_t cap);
// "miles_guard: <status>; allocations N (failed F, the last of B bytes) ...".
void StatusLine(char* out, size_t cap);
// The process's address space from one VirtualQuery walk: committed (of it private), free, the largest free block, in
// MB, and the number of regions. No heap; used in the failure lines.
void AddressSpaceText(char* out, size_t cap);

// The import slot of `dll`!`name` (both compared without case for the DLL, exactly for the name) in the image at
// `base`, or NULL. Every read is bounded by the image size and VirtualQuery.
DWORD* FindImportSlot(DWORD base, const char* dll, const char* name);

// ---- for the offline tests; the product calls none of these -------------------------------------------------
namespace Test
{
// Install on the image at `module` (instead of looking up kModule). NULL = installed, else the reason refused.
const char* InstallOn(HMODULE module);
const void* Wrapper();           // what the slot holds once installed
bool Installed();
const char* Status();
long Allocations();              // calls through the wrapper
long Failed();                   // of them, NULL returned by the previous function
long Inside();                   // calls inside the wrapper now
void Reset();                    // the slot back (as OnUnload), every counter forgotten, the real clock back
void SetClock(DWORD(WINAPI* tick)());  // the wrapper's clock (NULL = GetTickCount); set before InstallOn
long Samples();                  // address-space lines written at Miles allocations
}  // namespace Test
}  // namespace ProxyMilesGuard
