// proxy_miles_guard.cpp - the Miles Ogg plug-in's failed stream open no longer crashes the game (VP64 ticket 5352). See
// proxy_miles_guard.h.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Carried over from VP64 0.1b8 (fork #66, K67) on 2026-12-10; the fault is the Ogg plug-in's own, not the patch's. The
// import-slot walk follows proxy_wheel.cpp's (ticket 0755, this repository): the plug-in's import directory is read by
// name, as the loader reads it; no code byte of the EXE or of a Miles module is read, compared or reproduced (D83).
// Toolchain: clang-cl -m32, VC9 headers, C++03. x86 only (pointers are DWORDs).
#include "proxy_miles_guard.h"
#include <stdio.h>
#include <string.h>

namespace ProxyRtInt  // proxy_rt_internal.h (declared here so that the offline unit test needs no generated header)
{
void Log(const char* fmt, ...);
}  // namespace ProxyRtInt

namespace ProxyMilesGuard
{
const char kModule[] = "mssogg.asi";
const char kImportDll[] = "mss32.dll";
const char kImportName[] = "_AIL_mem_alloc_lock@4";

namespace
{
// ================================================================================================ state
AllocFn volatile g_prev = NULL;    // the slot's previous value (every call is forwarded to it)
DWORD* g_pSlot = NULL;
bool g_bTried = false;
bool g_bInstalled = false;
const char* g_szStatus = "not installed (no boot yet)";
char g_szStatusBuf[300] = {0};
char g_szReason[300] = {0};

volatile LONG g_allocs = 0;
volatile LONG g_failed = 0;
volatile LONG g_inside = 0;
volatile LONG g_lastFailBytes = 0;
volatile LONG g_loudLeft = kLoudFailures;
volatile LONG g_lastSample = 0;    // GetTickCount of the last address-space line (install or a stream open)
volatile LONG g_samples = 0;
DWORD(WINAPI* g_tick)() = &GetTickCount;  // the tests' clock

// ================================================================================================ the wrapper
// Runs on whichever thread Miles opens a stream on. No heap of its own; the failure line is formatted on the stack.
void* WINAPI ZeroingAlloc(DWORD bytes)
{
	InterlockedIncrement(&g_inside);
	InterlockedIncrement(&g_allocs);
	const AllocFn prev = g_prev;
	void* p = prev ? prev(bytes) : NULL;
	if (p)
	{
		memset(p, 0, bytes);
		const LONG last = g_lastSample;
		const LONG now = static_cast<LONG>(g_tick());
		if (static_cast<DWORD>(now - last) >= kSampleMs && InterlockedCompareExchange(&g_lastSample, now, last) == last)
		{
			char as[300];
			AddressSpaceText(as, sizeof(as));
			const LONG n = InterlockedIncrement(&g_samples);
			ProxyRtInt::Log("miles_guard: address space at a Miles allocation (sample %ld, at most one per %lu s): %s; "
			                "allocations %ld, failed %ld (VP64 ticket 5352)", static_cast<long>(n),
			                static_cast<unsigned long>(kSampleMs / 1000), as, static_cast<long>(g_allocs),
			                static_cast<long>(g_failed));
		}
	}
	else
	{
		InterlockedIncrement(&g_failed);
		InterlockedExchange(&g_lastFailBytes, static_cast<LONG>(bytes));
		if (InterlockedDecrement(&g_loudLeft) >= 0)
		{
			char as[300];
			AddressSpaceText(as, sizeof(as));
			ProxyRtInt::Log("LOUD: miles_guard: an allocation of %lu bytes by %s failed (failure %ld): the stream it was "
			                "for will not play, the game goes on; the address space now: %s (VP64 ticket 5352)",
			                static_cast<unsigned long>(bytes), kModule, static_cast<long>(g_failed), as);
		}
	}
	InterlockedDecrement(&g_inside);
	return p;
}

// ================================================================================================ the checks
bool IsReadable(DWORD addr, DWORD bytes)
{
	if (addr == 0 || bytes == 0) return false;
	DWORD at = addr;
	const DWORD end = addr + bytes;
	if (end < addr) return false;
	while (at < end)
	{
		MEMORY_BASIC_INFORMATION mbi;
		if (VirtualQuery(reinterpret_cast<LPCVOID>(at), &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
		if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
		    (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
		                    PAGE_EXECUTE_WRITECOPY)) == 0)
			return false;
		const DWORD regionEnd = reinterpret_cast<DWORD>(mbi.BaseAddress) + static_cast<DWORD>(mbi.RegionSize);
		if (regionEnd <= at) return false;
		at = regionEnd;
	}
	return true;
}

bool WriteSlot(DWORD* slot, DWORD value)
{
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(slot, sizeof(DWORD), PAGE_READWRITE, &old)) return false;
	InterlockedExchange(reinterpret_cast<LONG volatile*>(slot), static_cast<LONG>(value));
	VirtualProtect(slot, sizeof(DWORD), old, &ignored);
	return true;
}

// A compare-and-swap: a hook another module wrote on top of the wrapper is left alone. True when the slot held it.
bool RestoreSlot(DWORD* slot, DWORD previous, DWORD wrapper)
{
	if (slot == NULL) return false;
	DWORD old = 0, ignored = 0;
	if (!VirtualProtect(slot, sizeof(DWORD), PAGE_READWRITE, &old)) return false;
	const LONG was = InterlockedCompareExchange(reinterpret_cast<LONG volatile*>(slot), static_cast<LONG>(previous),
	                                            static_cast<LONG>(wrapper));
	VirtualProtect(slot, sizeof(DWORD), old, &ignored);
	return was == static_cast<LONG>(wrapper);
}

// NULL if the wrapper may be installed on the image at base (*slot set), else the reason.
const char* Verify(DWORD base, DWORD** slot)
{
	if (!IsReadable(base, sizeof(IMAGE_DOS_HEADER))) return "off: no image";
	DWORD* s = FindImportSlot(base, kImportDll, kImportName);
	if (s == NULL)
	{
		_snprintf_s(g_szReason, sizeof(g_szReason), _TRUNCATE, "off: no %s!%s import found by name in %s", kImportDll,
		            kImportName, kModule);
		return g_szReason;
	}
	if (*s == 0) return "off: the import slot is not bound";
	if (*s == reinterpret_cast<DWORD>(&ZeroingAlloc)) return "off: the import slot already holds this module's wrapper";
	*slot = s;
	return NULL;
}

const char* InstallAt(HMODULE module)
{
	if (g_bTried) return g_bInstalled ? NULL : g_szStatus;
	g_bTried = true;
	if (module == NULL)
	{
		_snprintf_s(g_szReason, sizeof(g_szReason), _TRUNCATE,
		            "off: %s is not loaded in this process (no Ogg stream can be opened, nothing to guard)", kModule);
		g_szStatus = g_szReason;
		ProxyRtInt::Log("miles_guard: %s (VP64 ticket 5352)", g_szStatus);
		return g_szStatus;
	}
	const DWORD base = reinterpret_cast<DWORD>(module);
	DWORD* slot = NULL;
	const char* problem = Verify(base, &slot);
	if (problem == NULL)
	{
		g_prev = reinterpret_cast<AllocFn>(*slot);
		if (!WriteSlot(slot, reinterpret_cast<DWORD>(&ZeroingAlloc)))
			problem = "off: the import slot could not be made writable";
	}
	if (problem != NULL)
	{
		g_prev = NULL;
		g_szStatus = problem;
		ProxyRtInt::Log("LOUD: miles_guard: a failed Ogg stream open can still crash the game as stock: %s (VP64 ticket "
		                "5352)", problem);
		return problem;
	}
	g_pSlot = slot;
	g_bInstalled = true;
	g_lastSample = static_cast<LONG>(g_tick());  // the install line carries the first sample
	_snprintf_s(g_szStatusBuf, sizeof(g_szStatusBuf), _TRUNCATE, "active (%s at 0x%08lX, its %s!%s slot 0x%08lX)",
	            kModule, static_cast<unsigned long>(base), kImportDll, kImportName,
	            static_cast<unsigned long>(reinterpret_cast<DWORD>(slot)));
	g_szStatus = g_szStatusBuf;
	char as[300];
	AddressSpaceText(as, sizeof(as));
	ProxyRtInt::Log("miles_guard: %s: the plug-in's allocations are cleared before use, so a failed Ogg stream open fails "
	                "cleanly instead of crashing (K67); address space at boot: %s (VP64 ticket 5352)",
	                g_szStatus, as);
	return NULL;
}

bool Unload()
{
	if (!g_bInstalled) return false;
	// The slot first: a call that read it before the restore may still be inside the wrapper, and it must find this
	// image mapped until it returns (the wait below is bounded; the image stays until DetachOnUnload returns).
	RestoreSlot(g_pSlot, reinterpret_cast<DWORD>(g_prev), reinterpret_cast<DWORD>(&ZeroingAlloc));
	for (DWORD waited = 0; g_inside != 0 && waited < kDrainMs; ++waited) Sleep(1);
	g_bInstalled = false;
	return true;
}
}  // namespace

// ================================================================================================ public
DWORD* FindImportSlot(DWORD base, const char* dll, const char* name)
{
	if (!IsReadable(base, sizeof(IMAGE_DOS_HEADER))) return NULL;
	const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x10000 ||
	    !IsReadable(base + dos->e_lfanew, sizeof(IMAGE_NT_HEADERS)))
		return NULL;
	const IMAGE_NT_HEADERS* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) return NULL;
	const DWORD size = nt->OptionalHeader.SizeOfImage;
	const size_t dllLen = strlen(dll) + 1;
	const size_t nameLen = strlen(name) + 1;
	const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if (dir.VirtualAddress == 0 || dir.Size == 0 || dir.VirtualAddress >= size) return NULL;
	for (DWORD desc = base + dir.VirtualAddress;; desc += sizeof(IMAGE_IMPORT_DESCRIPTOR))
	{
		if (desc + sizeof(IMAGE_IMPORT_DESCRIPTOR) > base + size || !IsReadable(desc, sizeof(IMAGE_IMPORT_DESCRIPTOR)))
			return NULL;
		const IMAGE_IMPORT_DESCRIPTOR* imp = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(desc);
		if (imp->Name == 0) return NULL;
		if (imp->Name >= size || imp->OriginalFirstThunk == 0 || imp->FirstThunk == 0 || imp->OriginalFirstThunk >= size ||
		    imp->FirstThunk >= size || imp->Name + dllLen > size || !IsReadable(base + imp->Name, static_cast<DWORD>(dllLen)) ||
		    _strnicmp(reinterpret_cast<const char*>(base + imp->Name), dll, dllLen) != 0)
			continue;
		DWORD at = base + imp->OriginalFirstThunk;
		DWORD iat = base + imp->FirstThunk;
		for (;; at += 4, iat += 4)
		{
			if (at + 4 > base + size || iat + 4 > base + size || !IsReadable(at, 4) || !IsReadable(iat, 4)) return NULL;
			const DWORD entry = *reinterpret_cast<const DWORD*>(at);
			if (entry == 0) break;
			if (IMAGE_SNAP_BY_ORDINAL32(entry) || entry >= size || entry + 2 + nameLen > size ||
			    !IsReadable(base + entry + 2, static_cast<DWORD>(nameLen)))
				continue;
			if (memcmp(reinterpret_cast<const char*>(base + entry + 2), name, nameLen) == 0)
				return reinterpret_cast<DWORD*>(iat);
		}
	}
}

void AddressSpaceText(char* out, size_t cap)
{
	if (!out || !cap) return;
	SYSTEM_INFO si;
	GetSystemInfo(&si);
	unsigned long long committed = 0, priv = 0, freeBytes = 0, largest = 0;
	unsigned long regions = 0;
	DWORD at = reinterpret_cast<DWORD>(si.lpMinimumApplicationAddress);
	const DWORD top = reinterpret_cast<DWORD>(si.lpMaximumApplicationAddress);
	while (at < top)
	{
		MEMORY_BASIC_INFORMATION mbi;
		if (VirtualQuery(reinterpret_cast<LPCVOID>(at), &mbi, sizeof(mbi)) != sizeof(mbi)) break;
		const DWORD len = static_cast<DWORD>(mbi.RegionSize);
		if (len == 0) break;
		++regions;
		if (mbi.State == MEM_FREE)
		{
			freeBytes += len;
			if (len > largest) largest = len;
		}
		else if (mbi.State == MEM_COMMIT)
		{
			committed += len;
			if (mbi.Type == MEM_PRIVATE) priv += len;
		}
		const DWORD next = reinterpret_cast<DWORD>(mbi.BaseAddress) + len;
		if (next <= at) break;
		at = next;
	}
	const double mb = 1024.0 * 1024.0;
	_snprintf_s(out, cap, _TRUNCATE,
	            "committed %.1f MB (private %.1f MB), free %.1f MB, largest free block %.1f MB, top 0x%08lX, %lu regions",
	            committed / mb, priv / mb, freeBytes / mb, largest / mb, static_cast<unsigned long>(top), regions);
}

void Install()
{
	InstallAt(GetModuleHandleA(kModule));
}

bool OnUnload(char* line, size_t cap)
{
	if (line && cap) line[0] = 0;
	if (!Unload()) return false;
	if (line && cap)
	{
		char counters[400];
		StatusLine(counters, sizeof(counters));
		_snprintf_s(line, cap, _TRUNCATE, "%s; the import slot given back (VP64 ticket 5352)", counters);
	}
	return true;
}

void StatusLine(char* out, size_t cap)
{
	if (!out || !cap) return;
	_snprintf_s(out, cap, _TRUNCATE, "miles_guard: %s; allocations %ld (failed %ld, the last failed one %ld bytes); "
	            "inside now %ld", g_szStatus, static_cast<long>(g_allocs), static_cast<long>(g_failed),
	            static_cast<long>(g_lastFailBytes), static_cast<long>(g_inside));
}

namespace Test
{
const char* InstallOn(HMODULE module) { return InstallAt(module); }
const void* Wrapper() { return reinterpret_cast<const void*>(&ZeroingAlloc); }
bool Installed() { return g_bInstalled; }
const char* Status() { return g_szStatus; }
long Allocations() { return g_allocs; }
long Failed() { return g_failed; }
long Inside() { return g_inside; }
void Reset()
{
	Unload();
	g_prev = NULL;
	g_pSlot = NULL;
	g_bTried = false;
	g_bInstalled = false;
	g_szStatus = "not installed (no boot yet)";
	g_allocs = 0;
	g_failed = 0;
	g_inside = 0;
	g_lastFailBytes = 0;
	g_loudLeft = kLoudFailures;
	g_lastSample = 0;
	g_samples = 0;
	g_tick = &GetTickCount;
}
void SetClock(DWORD(WINAPI* tick)()) { g_tick = tick ? tick : &GetTickCount; }
long Samples() { return g_samples; }
}  // namespace Test
}  // namespace ProxyMilesGuard
