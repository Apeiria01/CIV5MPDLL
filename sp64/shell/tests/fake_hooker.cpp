// fake_hooker.cpp - ticket 0877 step 2 (fork issue #14): a stand-in for another program's graphics hook, built as
// bin\fakehook\RTSSHooks.dll (the file name of RivaTuner Statistics Server's hook module, so the composite's scan and its
// jump chains name it as they would RTSS). Test program only: nothing of RTSS is used, shipped or run. Hand-written for
// this repository (GPL-3.0-or-later); it links its own copy of MinHook (shell/third_party/minhook), so its hooks are a
// second hooker's, independent of the composite's.
//
// test_host.exe --fake-hooker <this DLL> calls FakeHook_Install with dxgi's Present, Present1 and ResizeBuffers right after
// it creates its swap chain, before the composite loads: as RTSS does, the functions then begin with an E9 jump into this
// module. --fake-hooker-retake S calls FakeHook_Retake at S seconds: the hooker writes its own jump over the start again
// (MinHook's disable, then enable: the original bytes, then the jump to this module), as RTSS took dxgi's Present back after
// the first Present in the reporter's log, so the composite's detour is no longer reached. --fake-hooker-restore S calls
// FakeHook_Restore: the bytes the retake overwrote (the composite's jump) are written back.
// Every call is made by test_host's render thread between two frames (no Present runs meanwhile).
//
// Ticket 0895 adds two behaviours, chosen by the host's environment (read at FakeHook_Install):
//   FAKEHOOK_RETAKE_AFTER=K   RTSS's own timing (0877 step 3 (a2) [L]: its jump back over dxgi's Present about 1 s after
//                             the game's chain first presented): once another hooker has written over this hooker's jump on
//                             Present, the K-th Present that still reaches this hooker takes Present (and Present1,
//                             ResizeBuffers) back, from inside that Present (the bytes are behind the running call).
//   FAKEHOOK_VTABLE=1         FakeHook_Retake (or the K-th Present) also gives the swap chain object it saw last a vtable copy
//                             of its own whose Present slot calls dxgi's Present entry directly: a hooker that replaces the
//                             object's vtable pointer (the lost lead of the compositor's vtable route).
// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "MinHook.h"

typedef HRESULT(STDMETHODCALLTYPE* FnPresent)(void*, UINT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* FnPresent1)(void*, UINT, UINT, const void*);
typedef HRESULT(STDMETHODCALLTYPE* FnResize)(void*, UINT, UINT, UINT, UINT, UINT);

static const int kN = 3;            // Present, Present1, ResizeBuffers
static void* g_target[kN];
static void* g_tramp[kN];
static unsigned char g_saved[kN][5];
static bool g_haveSaved[kN];
static volatile LONG g_calls[kN];
static unsigned char g_mine[5];     // ticket 0895: this hooker's own first bytes on Present after its install
static int g_retakeAfter;           // FAKEHOOK_RETAKE_AFTER (0: only FakeHook_Retake)
static int g_overSeen;              // Presents seen with another hooker's bytes over this one's
static bool g_autoDone;
static bool g_vtableMode;           // FAKEHOOK_VTABLE=1
static void* volatile g_lastSc;     // the swap chain object of the last Present seen
static void* g_vtCopy[1 + 64];
static volatile LONG g_vtCalls;

static int Retake();

static HRESULT STDMETHODCALLTYPE FkVtPresent(void* sc, UINT a, UINT b)
{
	InterlockedIncrement(&g_vtCalls);
	return ((FnPresent)g_target[0])(sc, a, b);   // dxgi's entry: whatever jump is there, never the slot it replaced
}

static HRESULT STDMETHODCALLTYPE FkPresent(void* sc, UINT a, UINT b)
{
	InterlockedIncrement(&g_calls[0]);
	g_lastSc = sc;
	if (g_retakeAfter > 0 && !g_autoDone && g_target[0] && memcmp(g_target[0], g_mine, sizeof(g_mine)) != 0 &&
	    ++g_overSeen >= g_retakeAfter)
	{
		g_autoDone = true;
		Retake();
	}
	return ((FnPresent)g_tramp[0])(sc, a, b);
}
static HRESULT STDMETHODCALLTYPE FkPresent1(void* sc, UINT a, UINT b, const void* p)
{
	InterlockedIncrement(&g_calls[1]);
	return ((FnPresent1)g_tramp[1])(sc, a, b, p);
}
static HRESULT STDMETHODCALLTYPE FkResize(void* sc, UINT n, UINT w, UINT h, UINT f, UINT fl)
{
	InterlockedIncrement(&g_calls[2]);
	return ((FnResize)g_tramp[2])(sc, n, w, h, f, fl);
}
static void* const kDetour[kN] = {(void*)&FkPresent, (void*)&FkPresent1, (void*)&FkResize};

// targets[kN]: the functions to hook (NULL: skipped). Returns how many were hooked, -1 when MinHook did not start.
extern "C" __declspec(dllexport) int __cdecl FakeHook_Install(void* const* targets)
{
	if (MH_Initialize() != MH_OK) return -1;
	char v[16] = "";
	if (GetEnvironmentVariableA("FAKEHOOK_RETAKE_AFTER", v, sizeof(v)) && v[0]) g_retakeAfter = atoi(v);   // ticket 0895
	v[0] = 0;
	g_vtableMode = GetEnvironmentVariableA("FAKEHOOK_VTABLE", v, sizeof(v)) && v[0] == '1';
	int n = 0;
	for (int i = 0; i < kN; ++i)
	{
		if (!targets[i]) continue;
		if (MH_CreateHook(targets[i], kDetour[i], &g_tramp[i]) != MH_OK) continue;
		if (MH_EnableHook(targets[i]) != MH_OK) { MH_RemoveHook(targets[i]); continue; }
		g_target[i] = targets[i];
		++n;
	}
	if (g_target[0]) memcpy(g_mine, g_target[0], sizeof(g_mine));
	return n;
}

// Ticket 0895: the object seen last gets a vtable copy of this hooker's (64 slots: IDXGISwapChain1's 29 and more) whose
// Present slot is FkVtPresent. Returns 1 when made.
static int ReplaceVtable()
{
	void* sc = g_lastSc;
	if (!g_vtableMode || !sc) return 0;
	void** vt = *(void***)sc;
	memcpy(g_vtCopy, vt - 1, sizeof(g_vtCopy));
	g_vtCopy[1 + 8] = (void*)&FkVtPresent;   // IDXGISwapChain::Present
	InterlockedExchangePointer((PVOID volatile*)sc, (PVOID)(g_vtCopy + 1));
	return 1;
}

// Take every hooked function back: its first five bytes (now the composite's jump) are kept for FakeHook_Restore.
static int Retake()
{
	int n = 0;
	for (int i = 0; i < kN; ++i)
	{
		if (!g_target[i]) continue;
		memcpy(g_saved[i], g_target[i], sizeof(g_saved[i]));
		g_haveSaved[i] = true;
		if (MH_DisableHook(g_target[i]) == MH_OK && MH_EnableHook(g_target[i]) == MH_OK) ++n;
	}
	ReplaceVtable();
	return n;
}

extern "C" __declspec(dllexport) int __cdecl FakeHook_Retake()
{
	return Retake();
}

// Write back the bytes FakeHook_Retake found (the composite's jump), as a hooker that steps aside cleanly.
extern "C" __declspec(dllexport) int __cdecl FakeHook_Restore()
{
	int n = 0;
	for (int i = 0; i < kN; ++i)
	{
		if (!g_target[i] || !g_haveSaved[i]) continue;
		DWORD old = 0;
		if (!VirtualProtect(g_target[i], sizeof(g_saved[i]), PAGE_EXECUTE_READWRITE, &old)) continue;
		memcpy(g_target[i], g_saved[i], sizeof(g_saved[i]));
		VirtualProtect(g_target[i], sizeof(g_saved[i]), old, &old);
		FlushInstructionCache(GetCurrentProcess(), g_target[i], sizeof(g_saved[i]));
		g_haveSaved[i] = false;
		++n;
	}
	return n;
}

// How often each detour ran (Present, Present1, ResizeBuffers), for the host's log.
extern "C" __declspec(dllexport) long __cdecl FakeHook_Calls(int i)
{
	return i >= 0 && i < kN ? g_calls[i] : -1;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(h);
		// the hooks point into this module: never let it unload
		HMODULE pinned = NULL;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&DllMain, &pinned);
	}
	return TRUE;
}
