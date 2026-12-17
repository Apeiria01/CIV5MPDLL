// srv_savecheck_wire.cpp - vp64 patch (2026-12-17): the server side of srv_savecheck.h: the player's folder
// (SrvExeCrash::PlayerDir), server.log lines, the server's own out-stream chunk override (SrvRemote::SetStreamOutChunk)
// and the warning popup, shown by the proxy (kRtE_SaveWarn, handled in proxy_rt.cpp ServeSaveWarn).
#include "srv_savecheck.h"
#include "srv_remote.h"
#include "srv_exe_crash.h"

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
}  // namespace

void SrvSaveCheck::Run(const char* what, unsigned long long startedFt, SrvSaveCheck::RedoFn redo, void* pCtx)
{
	static std::wstring s_userDir;
	static bool s_userDirKnown = false;
	if(!s_userDirKnown)
	{
		std::string how;
		s_userDir = SrvExeCrash::PlayerDir(&how);
		s_userDirKnown = !s_userDir.empty();   // an empty answer (not found yet) is looked up again on the next save
		SrvLog("save check: player folder: %s (%s)", s_userDir.empty() ? "(not found)" : ToUtf8(s_userDir).c_str(),
		       how.c_str());
	}
	Hooks hooks;
	hooks.log = &SaveCheckLog;
	hooks.warn = &SaveCheckWarn;
	hooks.setChunk = &SaveCheckSetChunk;
	After(hooks, s_userDir, what, startedFt, redo, pCtx);
}
