// srv_remote_wbpath.cpp - ticket 5100 (VP64, carried over): a World Builder map file named by a relative path is
// found in the game folder, as the EXE's working folder resolves it in stock.
//
// The setup screen names a World Builder map (.Civ5Map) by the path Modding.GetMapFiles() gives: relative to the game
// folder for the maps of the game and its DLC ("Assets\DLC\DLC_SP_Maps\Maps\BeringStrait.Civ5Map"). In stock the DLL
// opens that path with CreateFileW in the EXE's process, whose working folder is the game folder. The server's working
// folder is its run folder, so the x64 DLL's ICvWorldBuilderMapLoader1::Preload found no file, left the map empty and
// CvGame::InitMap made a 1 x 1 map ("Empty World Builder Map!"); ICvGame1::Init2 then faulted on it. The five methods
// that take a map file name (Preload, PreviewPlayableCivCount, Save; the Lua methods GetMapPreview and GetMapPlayers in
// srv_remote_lua.cpp's WbServe) get the name rebased on game_dir here, as the 0864 disk check does (srv_ifaces.cpp's
// "0864 FILE EXIST" block); an absolute name and every other path of the server and the DLL are unchanged, and the
// process's working folder is not touched.
#include "srv_remote.h"
#include "vp_ids.gen.h"
#include "server_hooks.gen.h"
#include <windows.h>
#include <string.h>
#include <string>

// BEGIN 5100 WB MAP PATH (server/tests/wbpath/run_wbpath_test.py compiles this block on its own: keep it
// self-contained, Win32 and the C++ library only)
// Ticket 5100: name rebased on gameDir as the EXE's working folder would resolve it: '/' turned into '\'; a name with
// a drive ("C:...") or UNC ("\\...") stays as it is (slashes turned); a name that starts with one '\' takes gameDir's
// drive; any other name is gameDir + '\' + name. False (out untouched) for a NULL or empty name, a NULL or empty
// gameDir, or a result of MAX_PATH characters or more (the DLL's Lua methods copy the name into a MAX_PATH buffer):
// the caller then passes the name as given.
namespace wbpath
{
inline bool Rebase(const wchar_t* name, const wchar_t* gameDir, std::wstring& out)
{
	if(!name || !*name || !gameDir || !*gameDir)
		return false;
	std::wstring n(name);
	for(size_t i = 0; i < n.size(); ++i)
		if(n[i] == L'/')
			n[i] = L'\\';
	const bool bDrive = n.size() >= 2 && n[1] == L':';
	const bool bUnc = n.size() >= 2 && n[0] == L'\\' && n[1] == L'\\';
	if(bDrive || bUnc)
		return false;
	std::wstring g(gameDir);
	for(size_t i = 0; i < g.size(); ++i)
		if(g[i] == L'/')
			g[i] = L'\\';
	std::wstring path;
	if(n[0] == L'\\')
		path = (g.size() >= 2 && g[1] == L':' ? g.substr(0, 2) : std::wstring()) + n;
	else
		path = g + (g[g.size() - 1] == L'\\' ? L"" : L"\\") + n;
	if(path.size() >= MAX_PATH)
		return false;
	out = path;
	return true;
}

// The same for a UTF-8 name (the Lua methods' argument; the DLL turns it into UTF-16 with CP_UTF8).
inline bool RebaseUtf8(const char* name, const wchar_t* gameDir, std::string& out)
{
	if(!name || !*name)
		return false;
	const int nw = MultiByteToWideChar(CP_UTF8, 0, name, -1, NULL, 0);
	if(nw <= 0)
		return false;
	std::wstring w((size_t)nw, L'\0');
	if(!MultiByteToWideChar(CP_UTF8, 0, name, -1, &w[0], nw))
		return false;
	w.resize((size_t)nw - 1);
	std::wstring r;
	if(!Rebase(w.c_str(), gameDir, r))
		return false;
	const int nb = WideCharToMultiByte(CP_UTF8, 0, r.c_str(), -1, NULL, 0, NULL, NULL);
	if(nb <= 0)
		return false;
	std::string s((size_t)nb, '\0');
	if(!WideCharToMultiByte(CP_UTF8, 0, r.c_str(), -1, &s[0], nb, NULL, NULL))
		return false;
	s.resize((size_t)nb - 1);
	out = s;
	return true;
}
}  // namespace wbpath
// END 5100 WB MAP PATH

namespace
{
	// The first rebased name and the first name kept of each method are logged (Preload, PreviewPlayableCivCount, Save,
	// GetMapPreview, GetMapPlayers; anything else counts as the last).
	enum { kPreload, kPreview, kSave, kGetMapPreview, kGetMapPlayers, kOther, kNum };
	volatile long s_alRebased[kNum], s_alKept[kNum];
	int Slot(const char* what)
	{
		static const char* const kNames[kOther] = {"Preload", "PreviewPlayableCivCount", "Save", "GetMapPreview",
		                                           "GetMapPlayers"};
		for(int i = 0; i < kOther; ++i)
			if(what && !strcmp(what, kNames[i]))
				return i;
		return kOther;
	}

	const wchar_t* GameDirW()
	{
		static wchar_t s_wsz[MAX_PATH] = L"";
		static volatile long s_lDone = 0;
		if(!s_lDone)
		{
			wchar_t w[MAX_PATH] = L"";
			if(SrvGameDir() && *SrvGameDir() && !MultiByteToWideChar(CP_ACP, 0, SrvGameDir(), -1, w, MAX_PATH))
				w[0] = 0;
			wcscpy_s(s_wsz, w);
			InterlockedExchange(&s_lDone, 1);
		}
		return s_wsz;
	}

	// The name a method passes on to the DLL.
	const wchar_t* MapName(const char* what, const wchar_t* name, std::wstring& buf)
	{
		if(wbpath::Rebase(name, GameDirW(), buf))
		{
			if(InterlockedIncrement(&s_alRebased[Slot(what)]) == 1)
				SrvLog("remote: ticket 5100: World Builder %s(\"%ls\"): a relative map name, opened as \"%ls\" (the EXE's "
				       "working folder, the game folder; further rebased names of %s not logged)", what, name, buf.c_str(),
				       what);
			return buf.c_str();
		}
		if(name && *name && InterlockedIncrement(&s_alKept[Slot(what)]) == 1)
			SrvLog("remote: ticket 5100: World Builder %s(\"%ls\"): the map name passed as given (absolute, or no game "
			       "folder; further such names of %s not logged)", what, name, what);
		return name;
	}
}  // namespace

// Called by srv_remote_lua.cpp WbServe for GetMapPreview and GetMapPlayers: the rebased UTF-8 name, or false.
bool SrvWbMapPathUtf8(const char* what, const char* name, std::string& out)
{
	if(!wbpath::RebaseUtf8(name, GameDirW(), out))
	{
		if(name && *name && InterlockedIncrement(&s_alKept[Slot(what)]) == 1)
			SrvLog("remote: ticket 5100: World Builder %s(\"%s\"): the map name passed as given (absolute, or no game "
			       "folder; further such names of %s not logged)", what, name, what);
		return false;
	}
	if(InterlockedIncrement(&s_alRebased[Slot(what)]) == 1)
		SrvLog("remote: ticket 5100: World Builder %s(\"%s\"): a relative map name, opened as \"%s\" (the EXE's working "
		       "folder, the game folder; further rebased names of %s not logged)", what, name, out.c_str(), what);
	return true;
}

bool ServerHook_ICvWorldBuilderMapLoader2_Preload(ICvWorldBuilderMapLoader2* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	const wchar_t* a_wszFilename = args.wcstr();
	bool a_bScenario = static_cast<bool>(args.b());
	if(!args.ok())
		return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "ICvWorldBuilderMapLoader1::Preload(const wchar_t *, bool): bad arguments");
	std::wstring buf;
	const wchar_t* name = MapName("Preload", a_wszFilename, buf);
	const bool r_ = static_cast<ICvWorldBuilderMapLoader1*>(self)->Preload(name, a_bScenario);
	if(!r_)
		SrvLog("remote: LOUD: ticket 5100: World Builder Preload(\"%ls\", scenario %d) failed: the DLL could not read the "
		       "map file (a new game on it gets an empty map)", name ? name : L"(null)", a_bScenario ? 1 : 0);
	ret.b(r_);
	return true;
}

bool ServerHook_ICvWorldBuilderMapLoader2_PreviewPlayableCivCount(ICvWorldBuilderMapLoader2* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	const wchar_t* a_wszFilename = args.wcstr();
	if(!args.ok())
		return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "ICvWorldBuilderMapLoader1::PreviewPlayableCivCount(const wchar_t *): bad arguments");
	std::wstring buf;
	const unsigned int r_ = static_cast<ICvWorldBuilderMapLoader1*>(self)->PreviewPlayableCivCount(
	    MapName("PreviewPlayableCivCount", a_wszFilename, buf));
	ret.i32(static_cast<int32_t>(r_));
	return true;
}

bool ServerHook_ICvWorldBuilderMapLoader2_Save(ICvWorldBuilderMapLoader2* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	const wchar_t* a_wszFilename = args.wcstr();
	const char* a_szMapName = args.cstr();
	if(!args.ok())
		return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "ICvWorldBuilderMapLoader1::Save(const wchar_t *, const char *): bad arguments");
	std::wstring buf;
	const bool r_ = static_cast<ICvWorldBuilderMapLoader1*>(self)->Save(MapName("Save", a_wszFilename, buf), a_szMapName);
	ret.b(r_);
	return true;
}
