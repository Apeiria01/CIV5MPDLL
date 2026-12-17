// srv_savecheck_wire.cpp - vp64 patch (2026-12-17): the server side of srv_savecheck.h: the player's folder
// (SrvExeCrash::PlayerDir), server.log lines, the server's own out-stream chunk override (SrvRemote::SetStreamOutChunk),
// the 64-bit self-save (SrvSaveCiv5SaveFile of srv_save.cpp) and the warning popup, shown by the proxy
// (kRtE_SaveWarn, handled in proxy_rt.cpp ServeSaveWarn).
//
// vp64 patch (2026-12-17, EXE-initiated saves): menu SaveGame and the EXE's periodic AutoSave do not call the DLL's
// engine utility; the 32-bit EXE drives the serializers itself (ICvPreGame1::write ... ICvGame1::WriteSupportingClassData,
// each a top-level engine -> DLL call with an out-stream). ServerHook_ICvPreGame2_write records the start of that
// sequence; ServerHook_ICvGame2_WriteSupportingClassData, its last write, schedules a pending check. The ServiceThread
// of that channel polls the save file (PollPendingExeSave): once the EXE closed it (SaveFileClosed), it validates it
// (pure disk/zlib work, no DLL code). If the file is bad the recovery (64-bit self-save, verify, warn) waits for the
// next served call on the channel (OnCallBegin), because the serialization's engine calls (GetCacheFolderPath) need
// the proxy waiting on a call. Saves initiated by the DLL (RemoteEngineUtility::QuickSave/AutoSave/SaveGame) keep
// running the whole check inside the engine utility call (Run below); EngineSaveActive() keeps their nested
// serialization calls out of this path.
#include "srv_savecheck.h"
#include "srv_remote.h"
#include "srv_exe_crash.h"
#include "vp_ids.gen.h"
#include "server_hooks.gen.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
void SaveCheckLog(const char* szLine)
{
	SrvLog("%s", szLine);
}

void SaveCheckWarn(const char* szPath, const char* szWhy)
{
	vpipc::Channel& ch = SrvRt::Chan();
	vpipc::Writer& w = SrvRt::Begin(ch, vpw::kRtE_SaveWarn);
	w.str(szPath);
	w.str(szWhy);
	vpipc::Reader r;
	if(!SrvRt::End(ch, vpw::kRtE_SaveWarn, r))
		SrvLog("save check: LOUD: the proxy did not show the warning (the save may be corrupt)");
}

void SaveCheckSetChunk(unsigned int uBytes)
{
	SrvRemote::SetStreamOutChunk(uBytes);
}

// vp64 patch (2026-12-17): the 64-bit self-save: serialize the live game in this process and write a complete
// .Civ5Save at wszPath (SrvSaveCiv5SaveFile in srv_save.cpp: the existing file's header + the DLL's pregame and body,
// deflated by Civ5Pack, temp file and rename). No 32-bit stream, heap or IPC is involved.
bool SaveCheckSelfSave(const wchar_t* wszPath, std::string& why)
{
	ICvGameContext1* pCtx = SrvRemote::Context();
	if(!pCtx)
	{
		why = "the DLL's game context is not available";
		return false;
	}
	const std::string dlc = SrvCfgStr("save_dlc_exclude", "");
	return SrvSaveCiv5SaveFile(pCtx, wszPath, SrvGameDir(), dlc.c_str(), why);
}

SrvSaveCheck::Hooks MakeHooks()
{
	SrvSaveCheck::Hooks hooks;
	hooks.log = &SaveCheckLog;
	hooks.warn = &SaveCheckWarn;
	hooks.setChunk = &SaveCheckSetChunk;
	hooks.selfSave = &SaveCheckSelfSave;
	return hooks;
}

const std::wstring& PlayerDirCached()
{
	static std::wstring s_userDir;
	static bool s_userDirKnown = false;
	if(!s_userDirKnown)
	{
		std::string how;
		s_userDir = SrvExeCrash::PlayerDir(&how);
		s_userDirKnown = !s_userDir.empty();   // an empty answer (not found yet) is looked up again on the next save
		SrvLog("save check: player folder: %s (%s)", s_userDir.empty() ? "(not found)" : SrvSaveCheck::ToUtf8(s_userDir).c_str(),
		       how.c_str());
	}
	return s_userDir;
}

// ---- EXE-initiated save state (one save at a time; all fields under s_srwExe) --------------------------------
SRWLOCK s_srwExe = SRWLOCK_INIT;
volatile LONG s_lExeState = 0;   // 0 idle, 1 waiting for the file to close, 2 failed: waiting for a served call, 3 checking
int s_iExeChannel = -1;
unsigned long long s_ullExeStartedFt = 0;
unsigned long long s_ullExePendingMs = 0;
std::wstring s_wsExePath;
std::string s_strExeWhy, s_strExeLabel, s_strExeMode;
unsigned long long s_ullExeBeginFt = 0;
unsigned long long s_ullExeBeginMs = 0;

long ExeState()
{
	return InterlockedCompareExchange(&s_lExeState, 0, 0);
}

void ExeSaveNoteStart()
{
	if(SrvSaveCheck::EngineSaveActive())
		return;
	AcquireSRWLockExclusive(&s_srwExe);
	s_ullExeBeginFt = SrvSaveCheck::FileTimeNow();
	s_ullExeBeginMs = GetTickCount64();
	ReleaseSRWLockExclusive(&s_srwExe);
}
}  // namespace

void SrvSaveCheck::Run(const char* what, unsigned long long startedFt, SrvSaveCheck::RedoFn redo, void* pCtx)
{
	// vp64 patch (2026-12-17): a failure of the check itself must still end in the warning, not in an exception out of
	// the served call (which would end the server instead of letting the player know the save is bad).
	try
	{
		const std::wstring& userDir = PlayerDirCached();
		Hooks hooks = MakeHooks();
		After(hooks, userDir, what, startedFt, redo, pCtx);
	}
	catch(const std::exception& e)
	{
		try
		{
			const std::string why = std::string("the post-save check threw: ") + e.what();
			SrvLog("save check: LOUD: %s: %s; warning shown", what ? what : "Save", why.c_str());
			SaveCheckWarn("", why.c_str());
		}
		catch(...)
		{
			SrvLog("save check: LOUD: the post-save check threw and its warning could not be shown");
		}
	}
	catch(...)
	{
		try
		{
			SrvLog("save check: LOUD: the post-save check threw; warning shown");
			SaveCheckWarn("", "the post-save check threw");
		}
		catch(...)
		{
			SrvLog("save check: LOUD: the post-save check threw and its warning could not be shown");
		}
	}
}

void SrvSaveCheck::ExeSaveDetected(int iChannel, unsigned long long callFt)
{
	if(EngineSaveActive())
		return;   // nested in a DLL-initiated engine save: RemoteEngineUtility::* checks it after its call
	AcquireSRWLockExclusive(&s_srwExe);
	unsigned long long start = 0;
	if(s_ullExeBeginFt && GetTickCount64() - s_ullExeBeginMs <= 60000)
		start = s_ullExeBeginFt;
	s_ullExeBeginFt = 0;
	s_ullExeBeginMs = 0;
	if(!start)
		start = callFt;
	if(ExeState() != 2)
	{
		InterlockedExchange(&s_lExeState, 1);
		s_iExeChannel = iChannel;
		s_ullExeStartedFt = start;
		s_ullExePendingMs = GetTickCount64();
	}
	ReleaseSRWLockExclusive(&s_srwExe);
	SrvLog("save check: EXE-initiated save ended (channel %d); waiting for the save file to close", iChannel);
}

bool SrvSaveCheck::HasPendingExeSave()
{
	return ExeState() == 1;
}

void SrvSaveCheck::PollPendingExeSave(int iChannel)
{
	unsigned long long started = 0, tick = 0;
	AcquireSRWLockShared(&s_srwExe);
	const bool pending = ExeState() == 1 && s_iExeChannel == iChannel;
	if(pending)
	{
		started = s_ullExeStartedFt;
		tick = s_ullExePendingMs;
	}
	ReleaseSRWLockShared(&s_srwExe);
	if(!pending)
		return;
	const std::wstring& userDir = PlayerDirCached();
	if(!userDir.empty())
	{
		std::wstring path;
		std::string why;
		if(!NewestSaveSince(userDir, started, path, why))
		{
			if(GetTickCount64() - tick < 5000)
				return;   // the save file is not in the folder yet (give the EXE a moment)
		}
		else if(!SaveFileClosed(path.c_str()))
			return;   // the EXE still holds the file open: wait for its close
	}
	AcquireSRWLockExclusive(&s_srwExe);
	if(!(ExeState() == 1 && s_iExeChannel == iChannel))
	{
		ReleaseSRWLockExclusive(&s_srwExe);
		return;
	}
	InterlockedExchange(&s_lExeState, 3);   // checking (no longer pending)
	ReleaseSRWLockExclusive(&s_srwExe);
	Hooks hooks = MakeHooks();
	std::wstring path;
	std::string why, label, mode;
	ExeFirstResult r = kExeFirstSkipped;
	try
	{
		r = CheckExeSaveFirst(hooks, userDir, "Save", started, path, why, label, mode);
	}
	catch(const std::exception& e)
	{
		SrvLog("save check: EXE-initiated save: the check threw: %s; skipped", e.what());
	}
	catch(...)
	{
		SrvLog("save check: EXE-initiated save: the check threw; skipped");
	}
	if(r == kExeFirstFailed)
	{
		AcquireSRWLockExclusive(&s_srwExe);
		s_wsExePath = path;
		s_strExeWhy = why;
		s_strExeLabel = label;
		s_strExeMode = mode;
		s_iExeChannel = iChannel;
		InterlockedExchange(&s_lExeState, 2);   // recovery needs a served call (the proxy must be waiting)
		ReleaseSRWLockExclusive(&s_srwExe);
	}
	else
	{
		AcquireSRWLockExclusive(&s_srwExe);
		if(ExeState() == 3)
			InterlockedExchange(&s_lExeState, 0);
		ReleaseSRWLockExclusive(&s_srwExe);
	}
}

void SrvSaveCheck::OnCallBegin(int iChannel)
{
	if(EngineSaveActive())
		return;   // never start a self-save while the DLL is inside an engine-initiated save
	std::wstring path;
	std::string why, label, mode;
	AcquireSRWLockExclusive(&s_srwExe);
	if(!(ExeState() == 2 && s_iExeChannel == iChannel))
	{
		ReleaseSRWLockExclusive(&s_srwExe);
		return;
	}
	path = s_wsExePath;
	why = s_strExeWhy;
	label = s_strExeLabel;
	mode = s_strExeMode;
	s_wsExePath.clear();
	s_strExeWhy.clear();
	s_strExeLabel.clear();
	s_strExeMode.clear();
	InterlockedExchange(&s_lExeState, 0);
	ReleaseSRWLockExclusive(&s_srwExe);
	Hooks hooks = MakeHooks();
	try
	{
		FinishExeSaveFailed(hooks, path, label, mode, why);
	}
	catch(const std::exception& e)
	{
		SrvLog("save check: EXE-initiated save recovery threw: %s", e.what());
	}
	catch(...)
	{
		SrvLog("save check: EXE-initiated save recovery threw");
	}
}

// ---- engine -> DLL hooks (proxy -> server) ------------------------------------------------------------------
// ICvPreGame1::write(FDataStream&): the first write of an EXE-initiated save (the DLL's own engine-initiated saves
// are marked by EngineSaveActive and skip the start time). Body generated (ServerFwd_ICvPreGame2_write).
bool ServerHook_ICvPreGame2_write(ICvPreGame2* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	ExeSaveNoteStart();
	return ServerFwd_ICvPreGame2_write(self, args, ret, ch);
}

// ICvGame1::WriteSupportingClassData(FDataStream&): the last body write of every save (tokens 41248 bytes in the
// real game). After its response is sent the EXE closes the file; PollPendingExeSave waits for that.
bool ServerHook_ICvGame2_WriteSupportingClassData(ICvGame2* self, vpipc::Reader& args, vpipc::Writer& ret,
                                                  vpipc::Channel& ch)
{
	const unsigned long long t0 = SrvSaveCheck::FileTimeNow();
	const bool ok = ServerFwd_ICvGame2_WriteSupportingClassData(self, args, ret, ch);
	if(ok && !SrvSaveCheck::EngineSaveActive())
		SrvSaveCheck::ExeSaveDetected((int)ch.index(), t0);
	return ok;
}
