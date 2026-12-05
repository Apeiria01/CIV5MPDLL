// test_wbpath.cpp - ticket 5100 (VP64): a World Builder map named by a relative path is found in the game folder
// (sp64/server/src/remote/srv_remote_wbpath.cpp, block "5100 WB MAP PATH", extracted by run_wbpath_test.py into
// wbpath.gen.h). Usage: test_wbpath.exe WORKDIR, run with WORKDIR\run as the working folder (the server's run folder).
// The program makes WORKDIR\game\Assets\DLC\DLC_SP_Maps\Maps with a stand-in map file and a non-ASCII one.
// The "open" cases do what the DLL does with the name the server passes on: CreateFileW (Preload, PreviewPlayableCivCount)
// or MultiByteToWideChar(CP_UTF8) into a MAX_PATH buffer and CreateFileW (GetMapPreview, GetMapPlayers); the name passed
// on is the rebased one when Rebase is true, else the name as given (the server before 5100 always passed it as given).
// One line per case: "PASS name" or "FAIL name -- detail"; a last line "RESULT n/m"; exit 0 when every case passes,
// 1 otherwise, 2 on a set-up error.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <string>
#include "wbpath.gen.h"

static int s_nPass = 0, s_nAll = 0;

static void Result(const char* szName, bool bOk, const std::wstring& detail)
{
	++s_nAll;
	if(bOk)
	{
		++s_nPass;
		printf("PASS %s\n", szName);
	}
	else
		printf("FAIL %s -- %ls\n", szName, detail.c_str());
	fflush(stdout);
}

static std::wstring Slashes(std::wstring s)
{
	for(size_t i = 0; i < s.size(); ++i)
		if(s[i] == L'\\')
			s[i] = L'/';
	return s;
}

static bool Touch(const std::wstring& p)
{
	HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if(h == INVALID_HANDLE_VALUE)
		return false;
	DWORD n = 0;
	WriteFile(h, "CIV5MAP", 7, &n, NULL);
	CloseHandle(h);
	return true;
}

static bool Opens(const wchar_t* p)
{
	HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if(h == INVALID_HANDLE_VALUE)
		return false;
	CloseHandle(h);
	return true;
}

// The name the server passes on to the DLL for a wide-name method (Preload, PreviewPlayableCivCount, Save).
static std::wstring Passed(const std::wstring& name, const wchar_t* game)
{
	std::wstring out;
	return wbpath::Rebase(name.c_str(), game, out) ? out : name;
}

// The same for a Lua method (GetMapPreview, GetMapPlayers): UTF-8 in, the DLL's MAX_PATH UTF-16 buffer out.
static std::wstring PassedLua(const std::wstring& name, const wchar_t* game)
{
	char utf8[MAX_PATH * 4] = "";
	WideCharToMultiByte(CP_UTF8, 0, name.c_str(), -1, utf8, sizeof(utf8), NULL, NULL);
	std::string out;
	const std::string s = wbpath::RebaseUtf8(utf8, game, out) ? out : std::string(utf8);
	wchar_t w[MAX_PATH] = {0};
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w, MAX_PATH);
	return w;
}

static void Eq(const char* szName, bool bGot, const std::wstring& got, bool bWant, const std::wstring& want)
{
	const bool ok = bGot == bWant && (!bWant || got == want);
	Result(szName, ok, L"got " + std::wstring(bGot ? L"true \"" + got + L"\"" : L"false") + L", want " +
	                       std::wstring(bWant ? L"true \"" + want + L"\"" : L"false"));
}

int wmain(int argc, wchar_t** argv)
{
	if(argc < 2)
	{
		printf("usage: test_wbpath.exe WORKDIR\n");
		return 2;
	}
	wchar_t full[MAX_PATH];
	if(!GetFullPathNameW(argv[1], MAX_PATH, full, NULL))
		return 2;
	const std::wstring work(full);
	const std::wstring game = work + L"\\game";
	const std::wstring run = work + L"\\run";
	const std::wstring maps = game + L"\\Assets\\DLC\\DLC_SP_Maps\\Maps";
	CreateDirectoryW(game.c_str(), NULL);
	CreateDirectoryW(run.c_str(), NULL);
	CreateDirectoryW((game + L"\\Assets").c_str(), NULL);
	CreateDirectoryW((game + L"\\Assets\\DLC").c_str(), NULL);
	CreateDirectoryW((game + L"\\Assets\\DLC\\DLC_SP_Maps").c_str(), NULL);
	CreateDirectoryW(maps.c_str(), NULL);
	const std::wstring rel = L"Assets\\DLC\\DLC_SP_Maps\\Maps\\BeringStrait5100.Civ5Map";
	const std::wstring relWide = L"Assets\\DLC\\DLC_SP_Maps\\Maps\\Carte \u00e9\u4e16 5100.Civ5Map";
	const std::wstring file = game + L"\\" + rel;
	const std::wstring fileWide = game + L"\\" + relWide;
	if(!Touch(file) || !Touch(fileWide) || !SetCurrentDirectoryW(run.c_str()))
	{
		printf("set-up failed: could not write the files under %ls or enter %ls\n", maps.c_str(), run.c_str());
		return 2;
	}
	const std::wstring gameTrail = game + L"\\";
	const std::wstring rootRel = file.substr(2);	// "\...\BeringStrait5100.Civ5Map" without the drive

	// The crash's cause: from the run folder, the name as the setup screen gives it does not open.
	Result("set-up: the relative name does not open from the run folder as given", !Opens(rel.c_str()), rel);

	// The DLL's open of the name the server passes on, from the run folder (the server's working folder).
	Result("Preload: a relative stock map opens from the run folder", Opens(Passed(rel, game.c_str()).c_str()),
	       Passed(rel, game.c_str()));
	Result("Preload: relative with '/' separators opens", Opens(Passed(Slashes(rel), game.c_str()).c_str()),
	       Passed(Slashes(rel), game.c_str()));
	Result("Preload: relative non-ASCII map name opens", Opens(Passed(relWide, game.c_str()).c_str()),
	       Passed(relWide, game.c_str()));
	Result("Preload: game folder with a trailing separator", Opens(Passed(rel, gameTrail.c_str()).c_str()),
	       Passed(rel, gameTrail.c_str()));
	Result("Preload: game folder with '/' separators", Opens(Passed(rel, Slashes(game).c_str()).c_str()),
	       Passed(rel, Slashes(game).c_str()));
	Result("Preload: root-relative takes the game folder's drive", Opens(Passed(rootRel, game.c_str()).c_str()),
	       Passed(rootRel, game.c_str()));
	Result("Preload: an absolute map (the user's Maps folder) opens as given", Opens(Passed(file, game.c_str()).c_str()),
	       Passed(file, game.c_str()));
	Result("GetMapPreview: a relative stock map opens from the run folder", Opens(PassedLua(rel, game.c_str()).c_str()),
	       PassedLua(rel, game.c_str()));
	Result("GetMapPreview: relative non-ASCII map name opens", Opens(PassedLua(relWide, game.c_str()).c_str()),
	       PassedLua(relWide, game.c_str()));
	Result("GetMapPlayers: an absolute map opens as given", Opens(PassedLua(file, game.c_str()).c_str()),
	       PassedLua(file, game.c_str()));

	// Rebase's exact results.
	std::wstring o;
	bool b = wbpath::Rebase(rel.c_str(), game.c_str(), o);
	Eq("Rebase: relative", b, o, true, file);
	o.clear();
	b = wbpath::Rebase(Slashes(rel).c_str(), Slashes(game).c_str(), o);
	Eq("Rebase: '/' turned into '\\' in name and game folder", b, o, true, file);
	o.clear();
	b = wbpath::Rebase(rel.c_str(), gameTrail.c_str(), o);
	Eq("Rebase: no doubled separator after a trailing one", b, o, true, file);
	o.clear();
	b = wbpath::Rebase(rootRel.c_str(), game.c_str(), o);
	Eq("Rebase: root-relative gets the drive", b, o, true, file);
	std::string u;
	const bool bu = wbpath::RebaseUtf8("Assets/Maps/X.Civ5Map", L"C:\\Game", u);
	Result("RebaseUtf8: relative", bu && u == "C:\\Game\\Assets\\Maps\\X.Civ5Map",
	       bu ? std::wstring(u.begin(), u.end()) : L"false");
	// refused: the name stays as given
	o = L"untouched";
	b = wbpath::Rebase(file.c_str(), game.c_str(), o);
	Eq("Rebase refuses: absolute with a drive", b, o, false, L"");
	Result("Rebase refuses: out untouched", o == L"untouched", o);
	b = wbpath::Rebase(L"\\\\server\\share\\X.Civ5Map", game.c_str(), o);
	Eq("Rebase refuses: UNC", b, o, false, L"");
	b = wbpath::Rebase(L"//server/share/X.Civ5Map", game.c_str(), o);
	Eq("Rebase refuses: UNC with '/'", b, o, false, L"");
	b = wbpath::Rebase(L"C:X.Civ5Map", game.c_str(), o);
	Eq("Rebase refuses: drive-relative (has a drive)", b, o, false, L"");
	b = wbpath::Rebase(L"", game.c_str(), o);
	Eq("Rebase refuses: empty name", b, o, false, L"");
	b = wbpath::Rebase(NULL, game.c_str(), o);
	Eq("Rebase refuses: NULL name", b, o, false, L"");
	b = wbpath::Rebase(rel.c_str(), L"", o);
	Eq("Rebase refuses: empty game folder", b, o, false, L"");
	b = wbpath::Rebase(rel.c_str(), NULL, o);
	Eq("Rebase refuses: NULL game folder", b, o, false, L"");
	const std::wstring longName = L"Assets\\" + std::wstring(MAX_PATH, L'a') + L".Civ5Map";
	b = wbpath::Rebase(longName.c_str(), game.c_str(), o);
	Eq("Rebase refuses: a result of MAX_PATH characters or more", b, o, false, L"");
	Result("RebaseUtf8 refuses: absolute", !wbpath::RebaseUtf8("C:\\Maps\\X.Civ5Map", L"C:\\Game", u), L"rebased");
	Result("RebaseUtf8 refuses: NULL", !wbpath::RebaseUtf8(NULL, L"C:\\Game", u), L"rebased");
	Result("RebaseUtf8 refuses: empty", !wbpath::RebaseUtf8("", L"C:\\Game", u), L"rebased");
	Result("RebaseUtf8 refuses: no game folder", !wbpath::RebaseUtf8("Assets\\X.Civ5Map", L"", u), L"rebased");
	// the not-found case stays not found
	Result("Preload: a missing relative map still does not open",
	       !Opens(Passed(L"Assets\\Maps\\Missing5100.Civ5Map", game.c_str()).c_str()), L"opened");

	printf("RESULT %d/%d\n", s_nPass, s_nAll);
	return s_nPass == s_nAll ? 0 : 1;
}
