// srv_savecheck.h - vp64 patch (2026-12-17): post-save verification and the 1 MB retry, in the 64-bit server.
//
// Moved here from the proxy (proxy_savecheck.cpp of commit 2a765cbb): the 32-bit EXE holds neither the save file nor
// its inflated body any more. RemoteEngineUtility (srv_remote_objects.cpp) calls Run() after each QuickSave /
// AutoSave / SaveGame the DLL asked the engine for, i.e. after the engine wrote header + pregame and closed the file:
//   - find the newest .Civ5Save under <player>\Saves and <player>\ModdedSaves written since the call;
//   - read it and inflate every body piece into one reused 1 MB buffer (Civ5Split / zlib), logging one line;
//   - on failure: set the server's own out-stream chunk override to 1 MB, call the same engine save again through
//     the remote object (the redo callback), restore the default, validate the new file; still failing: one LOUD
//     line and the warning popup, shown by the proxy (kRtE_SaveWarn).
// The fault injection of the test stays VPPROXY_SAVE_CHECK_FAULT (first / second / all) or
// <player>\SP64\save-check-fault.txt, read in the server now.
//
// The pure part (After and its helpers) has no server dependency beyond srv_civ5save.cpp + zlib: it takes the player
// folder and three callbacks (Hooks), so a standalone test builds it as it is (savecheck64_test). The server glue
// (player folder, SrvLog, kRtE_SaveWarn, SrvRemote::SetStreamOutChunk) is in srv_savecheck_wire.cpp.
#pragma once
#include <string>

namespace SrvSaveCheck
{
typedef void (*RedoFn)(void* pCtx);

struct Hooks
{
	void (*log)(const char* szLine);                               // one line for server.log
	void (*warn)(const char* szPathUtf8, const char* szWhyUtf8);   // the player's warning (proxy popup)
	void (*setChunk)(unsigned int uBytes);                         // out-stream chunk override (0 = default)
};

// GetSystemTimeAsFileTime as one 64-bit value (100 ns ticks), the clock Civ5NewestSaveSince compares with.
unsigned long long FileTimeNow();
// UTF-8 form of a wide path/string (for the log and the proxy's warning box).
std::string ToUtf8(const std::wstring& wstr);
// The newest .Civ5Save under <wstrUserDir>\Saves or <wstrUserDir>\ModdedSaves whose write time is >= sinceFt.
bool NewestSaveSince(const std::wstring& wstrUserDir, unsigned long long sinceFt, std::wstring& wstrPath,
                     std::string& why);
// Reads a save file from disk: header, pregame, u32 2 + the piece chain, then inflates every body piece into one
// reused 1 MB buffer. Fails when the file cannot be read, has no body or the zlib stream is damaged or empty.
bool ValidatePath(const wchar_t* wszPath, std::string& why, unsigned long long* pBodyBytes, unsigned int* pPieces);
// The fault injection mode ("first" / "second" / "all" / "").
std::string FaultMode(const std::wstring& wstrUserDir);
// After a save call that started at startedFt (FileTimeNow before it): check, retry through redo(pCtx) on failure,
// warn through hooks.warn if the retry's file fails too.
void After(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what, unsigned long long startedFt,
           RedoFn redo, void* pCtx);
// Server glue (srv_savecheck_wire.cpp).
void Run(const char* what, unsigned long long startedFt, RedoFn redo, void* pCtx);
}  // namespace SrvSaveCheck
