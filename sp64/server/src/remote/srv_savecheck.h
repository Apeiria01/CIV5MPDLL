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
// with 1 MB chunks (when redo is NULL: no engine retry, straight to the 64-bit self-save); on failure again
// self-save through hooks.selfSave; warn through hooks.warn if that fails too.
// what == "Save" (an EXE-initiated save: the 32-bit EXE called the DLL's serializers directly) takes the save's
// kind for the log lines from the file name (AutoSave / QuickSave / SaveGame).
void After(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what, unsigned long long startedFt,
           RedoFn redo, void* pCtx);

// ---- EXE-initiated saves (menu SaveGame, the EXE's periodic AutoSave; no redo callback) --------------------------
// The 32-bit EXE owns the save file and closes it after the DLL's last Write call returned: true once no other
// process has it open (CreateFileW with no sharing; another open handle makes it fail with a sharing violation).
bool SaveFileClosed(const wchar_t* wszPath);
enum ExeFirstResult
{
	kExeFirstSkipped,   // no player folder or no new save since startedFt (logged)
	kExeFirstOk,        // the file validates (logged)
	kExeFirstFailed     // logged FAILED; path/why/label/mode filled for FinishExeSaveFailed
};
// First check of an EXE-initiated save: find the newest .Civ5Save since startedFt, label it from the path, validate
// it (fault injection included). Pure disk/zlib work: no DLL code runs, so the channel thread can call it while the
// proxy is idle.
ExeFirstResult CheckExeSaveFirst(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what,
                                 unsigned long long startedFt, std::wstring& wstrPath, std::string& strWhy,
                                 std::string& strLabel, std::string& strMode);
// The rest of an EXE-initiated save that failed its first check: 64-bit self-save (hooks.selfSave), verify it,
// warn through hooks.warn if that fails too. Runs DLL code, so the server calls it inside a served call (the proxy
// is waiting on that call and answers the engine calls the serialization makes, e.g. GetCacheFolderPath).
void FinishExeSaveFailed(const Hooks& hooks, const std::wstring& wstrPath, const std::string& strLabel,
                         const std::string& strMode, const std::string& strWhy);

// Marks an engine save the DLL asked for (RemoteEngineUtility::QuickSave/AutoSave/SaveGame): the nested
// ICvPreGame1::write ... WriteSupportingClassData calls belong to it and must not schedule an EXE-save check.
void EngineSaveScopeEnter();
void EngineSaveScopeLeave();
bool EngineSaveActive();
struct EngineSaveScope
{
	EngineSaveScope() { EngineSaveScopeEnter(); }
	~EngineSaveScope() { EngineSaveScopeLeave(); }
};

// Server glue (srv_savecheck_wire.cpp).
void Run(const char* what, unsigned long long startedFt, RedoFn redo, void* pCtx);
// EXE-initiated save glue: hooks of ICvPreGame1::write and ICvGame1::WriteSupportingClassData, the pending check
// polled by the channel thread (ServiceThread), and the recovery run at the start of the next served call.
void ExeSaveDetected(int iChannel, unsigned long long callFt);
bool HasPendingExeSave();
void PollPendingExeSave(int iChannel);
void OnCallBegin(int iChannel);
}  // namespace SrvSaveCheck
