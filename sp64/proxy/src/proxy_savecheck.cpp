// proxy_savecheck.cpp - vp64 patch (2026-12-17): post-save verification.
// After QuickSave / AutoSave / SaveGame returns, re-read the newest save file written by the call and inflate all of
// its body pieces. On failure, ask the server for 1 MB out-stream chunks and run the same save again; if the second
// file fails too, show a warning. The check never keeps the inflated body (one 1 MB buffer). The fault injection
// variable VPPROXY_SAVE_CHECK_FAULT (first / second / all) exists for the test only.
#include "proxy_rt_internal.h"
#include "proxy_ifaces.gen.h"
#include "proxy_civ5save.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>

using namespace ProxyRtInt;

// CvGameCoreDLLUtil_Win32Headers.h defines NOUSER / NOMB before Windows.h: declare the one user32 function used here.
extern "C" __declspec(dllimport) int __stdcall MessageBoxW(void* hWnd, const wchar_t* lpText,
                                                      const wchar_t* lpCaption, unsigned int uType);

namespace
{
unsigned long long SaveCheckFileTimeNow()
{
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	return ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

const char* SaveCheckFaultMode()
{
	// Test hook: <userDir>\\SP64\\save-check-fault.txt (first / second / all), or the same value in the variable.
	static char s[16] = {};
	s[0] = 0;
	std::string data;
	const std::string path = ProxyRt::SaveUserDir() + "\\SP64\\save-check-fault.txt";
	if(Civ5ReadFile(path.c_str(), data))
	{
		size_t i = 0;
		while(i + 1 < sizeof(s) && i < data.size() && data[i] != '\r' && data[i] != '\n' && data[i] != ' ')
			s[i] = data[i], ++i;
		s[i] = 0;
	}
	if(!s[0])
	{
		const DWORD n = GetEnvironmentVariableA("VPPROXY_SAVE_CHECK_FAULT", s, sizeof(s));
		if(!n) s[0] = 0;
	}
	return s;
}

bool SaveCheckForcedFail(int attempt)
{
	const char* f = SaveCheckFaultMode();
	if(strcmp(f, "all") == 0) return true;
	if(strcmp(f, "first") == 0) return attempt == 1;
	if(strcmp(f, "second") == 0) return attempt == 2;
	return false;
}

void SaveCheckWarn(const std::string& path, const std::string& why)
{
	wchar_t wpath[1024] = L"";
	wchar_t wwhy[512] = L"";
	MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath, (int)(sizeof(wpath) / sizeof(wpath[0])));
	MultiByteToWideChar(CP_UTF8, 0, why.c_str(), -1, wwhy, (int)(sizeof(wwhy) / sizeof(wwhy[0])));
	wchar_t msg[2048];
	swprintf_s(msg, sizeof(msg) / sizeof(msg[0]), L"\u5b58\u6863\u6821\u9a8c\u5931\u8d25\uff1a4MB \u548c 1MB \u4e24\u6b21\u5c1d\u8bd5\u540e\u4ecd\u65e0\u6cd5\u901a\u8fc7\u8bfb\u53d6\u6821\u9a8c\u3002\n\u5b58\u6863\u53ef\u80fd\u5df2\u7ecf\u635f\u574f\uff0c\u8bf7\u4fdd\u7559\u4e0a\u4e00\u4efd\u53ef\u7528\u5b58\u6863\u3002\n\n\u6587\u4ef6\uff1a%s\n\u539f\u56e0\uff1a%s", wpath, wwhy);
	MessageBoxW(NULL, msg, L"Super Power 64 \u4f4d\u8865\u4e01", 0x30u | 0x10000u | 0x40000u  /* MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST (MB_OK = 0) */);
}

bool SaveCheckSetServerChunk(vpipc::Channel& ch, uint32_t bytes)
{
	vpipc::Writer& w = ProxyRt::Begin(ch, vpw::kRt_SetStreamOutChunk);
	w.u32(bytes);
	vpipc::Reader r;
	return ProxyRt::End(ch, vpw::kRt_SetStreamOutChunk, r);
}

struct SaveTryResult
{
	bool found;
	bool ok;
	std::string path;
	std::string why;
	unsigned long long bytes;
	unsigned int pieces;
};

SaveTryResult SaveCheckTry(const std::string& dir, unsigned long long sinceFt, int attempt)
{
	SaveTryResult res;
	res.found = false;
	res.ok = false;
	res.bytes = 0;
	res.pieces = 0;
	res.found = Civ5NewestSaveSince(dir, sinceFt, res.path, res.why);
	if(!res.found)
		return res;
	if(SaveCheckForcedFail(attempt))
		res.why = "fault injection";
	else
		res.ok = Civ5ValidateSaveFile(res.path.c_str(), res.why, &res.bytes, &res.pieces);
	return res;
}

void SaveCheckAfter(ICvEngineUtility1* pDll, const char* what, int kind, bool bInitial, bool bPostTurn,
                    SaveGameTypes eSave, vpipc::Channel& ch, unsigned long long started)
{
	const std::string dir = ProxyRt::SaveUserDir();
	SaveTryResult first = SaveCheckTry(dir, started, 1);
	if(!first.found)
	{
		Log("save check: %s: no new .Civ5Save (%s); skipped", what, first.why.c_str());
		return;
	}
	if(first.ok)
	{
		Log("save check: %s: %s OK: body %llu bytes in %u piece(s)", what, first.path.c_str(), first.bytes,
		    first.pieces);
		return;
	}
	ProxyRtInt::LogErrPublic("save check: %s: %s FAILED: %s; retrying with 1 MB chunks", what, first.path.c_str(), first.why.c_str());
	if(!SaveCheckSetServerChunk(ch, 1u << 20))
	{
		ProxyRtInt::LogErrPublic("save check: could not set the out-stream chunk size to 1 MB; the file may be corrupt");
		SaveCheckWarn(first.path, first.why);
		return;
	}
	const unsigned long long retryStart = SaveCheckFileTimeNow();
	if(kind == 0)
		pDll->QuickSave();
	else if(kind == 1)
		pDll->AutoSave(bInitial, bPostTurn);
	else
		pDll->SaveGame(eSave);
	if(!SaveCheckSetServerChunk(ch, 0))
		ProxyRtInt::LogErrPublic("save check: could not restore the out-stream chunk size after the retry");
	SaveTryResult second = SaveCheckTry(dir, retryStart, 2);
	if(!second.found)
	{
		// A retry can overwrite the same file within the timestamp granularity: validate that path once more.
		second.found = true;
		second.path = first.path;
		if(SaveCheckForcedFail(2))
			second.why = "fault injection";
		else
			second.ok = Civ5ValidateSaveFile(second.path.c_str(), second.why, &second.bytes, &second.pieces);
	}
	if(second.ok)
	{
		Log("save check: %s: retry with 1 MB chunks OK: %s: body %llu bytes in %u piece(s)", what,
		    second.path.c_str(), second.bytes, second.pieces);
		return;
	}
	ProxyRtInt::LogErrPublic("save check: %s: retry with 1 MB chunks FAILED: %s: %s; warning shown", what,
	       second.path.c_str(), second.why.c_str());
	SaveCheckWarn(second.path.empty() ? first.path : second.path, second.why);
}
}  // namespace

bool EngHook_ICvEngineUtility4_QuickSave(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                         vpipc::Channel& ch)
{
	if(!args.ok())
		return ProxyRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "ICvEngineUtility1::QuickSave(): bad arguments");
	ICvEngineUtility1* pDll = static_cast<ICvEngineUtility1*>(self);
	const unsigned long long started = SaveCheckFileTimeNow();
	pDll->QuickSave();
	SaveCheckAfter(pDll, "QuickSave", 0, false, false, (SaveGameTypes)0, ch, started);
	return true;
}

bool EngHook_ICvEngineUtility4_AutoSave(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                        vpipc::Channel& ch)
{
	const bool bInitial = args.b();
	const bool bPostTurn = args.b();
	if(!args.ok())
		return ProxyRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "ICvEngineUtility1::AutoSave(bool, bool): bad arguments");
	ICvEngineUtility1* pDll = static_cast<ICvEngineUtility1*>(self);
	const unsigned long long started = SaveCheckFileTimeNow();
	pDll->AutoSave(bInitial, bPostTurn);
	SaveCheckAfter(pDll, "AutoSave", 1, bInitial, bPostTurn, (SaveGameTypes)0, ch, started);
	return true;
}

bool EngHook_ICvEngineUtility4_SaveGame(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                        vpipc::Channel& ch)
{
	const SaveGameTypes eSave = static_cast<SaveGameTypes>(args.i32());
	if(!args.ok())
		return ProxyRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "ICvEngineUtility1::SaveGame(SaveGameTypes): bad arguments");
	ICvEngineUtility1* pDll = static_cast<ICvEngineUtility1*>(self);
	const unsigned long long started = SaveCheckFileTimeNow();
	pDll->SaveGame(eSave);
	SaveCheckAfter(pDll, "SaveGame", 2, false, false, eSave, ch, started);
	return true;
}
