// srv_savecheck.h - vp64 patch (2026-12-17): post-save verification, the 1 MB engine retry and the 64-bit self-save,
// in the 64-bit server.
//
// Moved here from the proxy (proxy_savecheck.cpp of commit 2a765cbb): the 32-bit EXE holds neither the save file nor
// its inflated body any more. RemoteEngineUtility (srv_remote_objects.cpp) calls Run() after each QuickSave /
// AutoSave / SaveGame the DLL asked the engine for, i.e. after the engine wrote header + pregame and closed the file:
//   - find the newest .Civ5Save under <player>\Saves and <player>\ModdedSaves written since the call;
//   - read it and inflate every body piece into one reused 1 MB buffer (Civ5Split / zlib), logging one line;
//   - on failure: set the server's own out-stream chunk override to 1 MB, call the same engine save again through
//     the remote object (the redo callback), restore the default, validate the new file;
//   - on failure again: have the 64-bit server write the save itself (hooks.selfSave: serializes the live game and
//     writes a complete .Civ5Save over the failed file, no 32-bit path involved) and validate that file;
//   - still failing: one LOUD line and the warning popup, shown by the proxy (kRtE_SaveWarn).
// The fault injection of the test stays VPPROXY_SAVE_CHECK_FAULT (first / second / third / all) or
// <player>\SP64\save-check-fault.txt, read in the server now. The checks run in order (the engine's file, the 1 MB
// retry's, the 64-bit self-saved file) and a later one is reached only when the earlier one failed, so each mode
// forces every check up to its own: first = only the engine's file (the 1 MB retry succeeds); second = the engine's
// file and the 1 MB retry (the 64-bit self-save succeeds); third = all three (the self-saved file fails verification
// and the warning is shown); all = the same as third.
//
// The pure part (After and its helpers) has no server dependency beyond srv_civ5save.cpp + zlib: it takes the player
// folder and callbacks (Hooks), so a standalone test can build it as it is. The server glue (player
// folder, SrvLog, kRtE_SaveWarn, SrvRemote::SetStreamOutChunk, SrvSaveCiv5SaveFile) is in srv_savecheck_wire.cpp.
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
	// The 64-bit self-save: serialize the live game and write a complete .Civ5Save at wszPath (over the failed file);
	// false + why on failure, true with a description in why on success. NULL: no fallback (warn after the retry).
	bool (*selfSave)(const wchar_t* wszPath, std::string& why);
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
// The fault injection mode ("first" / "second" / "third" / "all" / "").
std::string FaultMode(const std::wstring& wstrUserDir);
// After a save call that started at startedFt (FileTimeNow before it): check; on failure retry through redo(pCtx)
// with 1 MB chunks; on failure again self-save through hooks.selfSave; warn through hooks.warn if that fails too.
void After(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what, unsigned long long startedFt,
           RedoFn redo, void* pCtx);
// Server glue (srv_savecheck_wire.cpp).
void Run(const char* what, unsigned long long startedFt, RedoFn redo, void* pCtx);
}  // namespace SrvSaveCheck
