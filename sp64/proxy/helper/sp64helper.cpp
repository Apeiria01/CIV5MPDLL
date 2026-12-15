// sp64helper.exe: the config.ini switch and the error popup of the Super Power 64-bit patch (issue 3520; decisions D118,
// D119, D120, D122, D125). Built by proxy/build_proxy.py step 5b (x86, static CRT, imports only kernel32, user32, gdi32,
// shell32) and shipped beside the proxy DLL. No network code (D120).
//
//   sp64helper on     [--config <config.ini>] [--options <sp64proxy.ini>] [--vp64-options <SP64Options.ini>]
//   sp64helper off    [--config <config.ini>] [--options <sp64proxy.ini>] [--vp64-options <SP64Options.ini>]
//   sp64helper status [--config <config.ini>] [--options <sp64proxy.ini>] [--vp64-options <SP64Options.ini>]
//   sp64helper failed --pid <EXE pid> --report <dir> [--options <sp64proxy.ini>] [--config <config.ini>]
//                     [--vp64-options <SP64Options.ini>] [--deadline-s N] [--no-ui] [--no-ui-choice open|remove|close]
//   sp64helper popup  --report <dir> [--options <sp64proxy.ini>] [--no-ui] [--no-ui-choice open|close]
//   sp64helper visual-additions on|off|status [--vp64-options <SP64Options.ini>] [--config <config.ini>]
//   sp64helper report [--config <config.ini>] [--options <sp64proxy.ini>] [--vp64-options <SP64Options.ini>] [--no-ui]
//   sp64helper                 (no argument, no console: a double-click in Explorer) asks, then makes the report
//
// report  (ticket 0861) the diagnostic report on demand, for a problem that is not a failure (a wrong picture, a
//         stutter): the error report's kind of folder, made by the player after the game. Written to
//         <folder of config.ini>\SP64\reports\<yyyymmdd-hhmmss>-diagnostic[-n]\ (the error reports' root, a name of
//         its own) and the same files in one stored zip beside it, <that folder>.zip. It holds report.txt (the switch's
//         state as status reads it, the run folders, the system lines of proxy_report.cpp SystemText without the EXE's
//         own process, what was attached and what not, the server's *.dmp named but never copied) and copies of
//         sp64proxy.ini, SP64Options.ini, GraphicsSettingsDX11.ini (beside config.ini), the pack's manifest.json (x64_dir=,
//         default VP64 beside the helper), shell_composite.log (<player>\Logs, the proxy's OutDirFor rule; also the newest
//         shell_composite.*.log when it is newer, ticket 0385's refused-rename case), every *.log
//         and *.txt of the newest run folder (run_root=, else <player>\Logs\SP64\run: the proxy's issue 0148 rule; the
//         newest by name, which starts with the time), the proxy's log of a boot without a run folder and log=. A file
//         over 256 KB keeps its first 64 KB and its last 192 KB. Every text goes through the error report's privacy
//         scrub (ScrubText, a copy of proxy_report.cpp Scrub). Not read: config.ini's other keys, saves, the run
//         folder's databases. Then Explorer opens with the zip selected (--no-ui prints "open: explorer /select,<zip>");
//         started by a double-click, a message box says where it is. Exit 0 done, 1 the folder, report.txt or the zip
//         could not be written, 2 usage.
//
// visual-additions (ticket 4931; docs/extras/flags-and-messages-design.md 1.7): the installer's one line, [Extras]
//         EnableVisualAdditions = 1 (on) or 0 (off) in SP64Options.ini, the player's choice: no side file, and on/off
//         above never touch it. status prints the value the patch's parser takes and whether a line decides it. Exit 0
//         ok, 1 failed (nothing changed), 2 usage.
//
// settings (2026-12-11): the switches the double-click window's fourth button lists, read-only through --no-ui (the
//         window itself writes the changed ones; [Logs] KeepRuns, [Renderer] ServerRenderer and friends). Exit 0.
//
// --config defaults to cfgini::ConfigIniPath() (VPPROXY_TEST_CONFIG_INI, C5_DOCUMENTS, else Documents), --options to
// sp64proxy.ini beside this EXE, --vp64-options to cfgini::OptionsIniPath() (SP64_OPTIONS, else SP64Options.ini beside
// config.ini: the proxy's own path rule). sp64proxy.ini is edited in place (one key's line; every other byte kept; temp +
// rename).
//
// The one switch (issue 0030, the MC's ruling of 2026-11-16): on and off set the whole shell configuration, config.ini's
// D33 keys and SP64Options.ini's [Renderer] ServerRenderer together (proxy_cfgini.h; installer-notes.md 9).
//
// on      (the installer) ServerRenderer = 1 in SP64Options.ini, config.ini's D33
//         keys on in the A'' form (proxy_cfgini.cpp), then mode=on and no failed= line in sp64proxy.ini. sp64proxy.ini must
//         exist first: config.ini is never left in D33 while the proxy would boot the 32-bit DLL. Exit 0 ok, 1 refused
//         (nothing changed).
// off     (the off switch; the failed popup's "Remove 64bit patch", D240) config.ini back to the player's values, then
//         SP64Options.ini, then mode=off. A config.ini
//         that cannot be restored leaves everything else as it is (D33 with the 32-bit DLL would draw no terrain); a
//         SP64Options.ini that cannot be restored still gives mode=off, with exit 1. Exit 0 ok, 1 failed. Without a
//         usable side file (on never ran, or the file was lost or damaged) the file is left as it is and the output
//         line says so (issue 0378: a key at 1 may be the player's own; nothing is reset to 0).
// status  prints config.ini's and SP64Options.ini's states and the keys that differ, and mode / failed from sp64proxy.ini.
//         Then (ticket 0872, K15's grey world) the game DLL lines: whether the CvGameCore_Expansion2.dll beside the
//         helper is the proxy (shell_composite.sha256's proxy line; else the kept x86 DLL's bytes mean it is not), every
//         other CvGameCore_Expansion2.dll under <folder of config.ini>\MODS (two levels), and, only while config.ini
//         holds the patch's settings (on or partial), one "status: WARNING: " line in plain words when the game would
//         load another DLL. The report verb carries the same lines under [game DLL] and puts the warning first.
//         Exit 0 off, 3 on (both files), 4 partial (or the two files differ), 5 no config.ini (or no [DisableSystems]).
// failed  started by the proxy (issue 3523) after it has written the report folder, when the 64-bit path fails in a
//         D33 session: waits until the EXE (--pid) has ended (S0, release-driver.md W3c.2: the EXE writes config.ini only
//         at its start, so a restore after its end stays), then the popup. The patch STAYS ON (D240, ticket 0682):
//         nothing is restored or set, the next start uses the Super Power 64-bit patch again, and Close keeps it so. The popup's
//         opt-in button "Remove 64bit patch" runs off (config.ini and SP64Options.ini back, mode=off); its result is
//         added to the popup and to helper.log. Two stages keep the switch-off of before D240 (off's config.ini and
//         SP64Options.ini parts, then failed=1 in sp64proxy.ini, which the proxy reads as mode=off), with no Remove button
//         (the patch is off already): off-switch (ticket 0635: the patch was switched off) and exe-build (ticket 0588:
//         an EXE build this patch does not support, where every start would end with no play). Stage fallback-dll (ticket
//         0721: the 32-bit DLL could not be loaded, so the proxy ended the game rather than hand the EXE no context; also
//         in a stock session) changes nothing and has no Remove button: its words ask for a new installation. Stage
//         exe-not-dx11 (ticket 0863: the DX9 or Touch EXE of a supported build) changes nothing and has no Remove button:
//         its first line says the patch runs only in the DirectX 11 version and stays on. Every step is logged to
//         <report>\helper.log. The EXE not ended within --deadline-s (default 180): nothing is restored and nothing is
//         set, no Remove button, the popup says so (exit 3). config.ini not restorable (a switch-off stage): failed= is
//         not written (exit 4). Exit 0 done, 1 the report folder is missing (the rest done), 2 usage. A Remove that fails
//         does not change the exit code (the popup and helper.log say what failed).
// popup   a failure in a stock session (D125: config.ini was not ours): the popup only, nothing restored or set. Its
//         first line follows the report's stage (issue 0361; ReportStage): at the boot (pack, server-start, handshake)
//         the game goes on as the 32-bit game; after a server death in a game (server-death) the proxy ended the EXE
//         (on_server_death=exit), so the line says the game had to end; the server refused a save of the other DLL
//         variant (save-variant, ticket 0354): the save cannot be loaded with the installed version, so the game had
//         to end; the EXE itself crashed (exe-crash, ticket 0418: the server wrote the report and started the popup):
//         the game crashed, not the server; the DLL in the server stopped on a failed check (dll-fatal, ticket 0422: the
//         server wrote the report and started the popup): the game stopped on an internal check in the game's DLL; the
//         game was started in its DirectX 9 or Touch version (exe-not-dx11, ticket 0863): the patch runs only in the
//         DirectX 11 version and stays on. Exit 0, 1 report folder missing, 2 usage.
//
// The popup: (ticket 0511) first the server's own reason when report.txt's [failure] names one ("server's reason: ",
// proxy_report.cpp ServerReason), what happened, what the report holds (the first line of <report>\popup-summary.txt
// when the proxy wrote one, after a server's reason as "Details: <that line>", else a fixed line), a line when the folder holds a *.dmp, the report's path, the hand-in line (handin= of
// sp64proxy.ini, else the repository's new-issue page, D122) and that issues there are public (D122). Buttons "Open
// folder", "Remove 64bit patch" (failed only, when the patch stayed on; D240) and "Close". --no-ui prints it as
// "popup: ..." lines and opens no window: the only form tests use on the workstation (docs/briefs/COMMON.md rule 14);
// --no-ui-choice says which button the printed popup "presses" (open prints the folder; remove runs off and prints
// "remove: ..." lines; close keeps the patch as it is).
// Knowledge base: research/06-tooling-and-workflows/release-driver.md W3c.
#include "proxy_cfgini.h"
#include "proxy_session_keys.h"  // proxy/src: the build and the tests pass /I proxy/src

#include <windows.h>
#include <shellapi.h>

#include "proxy_hags.h"  // proxy/src, header only (ticket 0869: the HAGS line)
#include "../../shell/common/vp_overlays.h"  // header only, by path (ticket 0877: RTSS and the known overlays)

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include <algorithm>
#include <string>
#include <vector>

namespace
{
int g_lang = 0;  // 0 简体中文, 1 English (the GUI's choice; the command lines default to Chinese)
const wchar_t* const kTitle = L"Super Power 64 位补丁：错误报告";
const wchar_t* const kDefaultHandin[2] = {
	L"请把 .zip 文件上传到 QQ 群的反馈文件夹（群文件 → 反馈）。",
	L"Upload the .zip file to the QQ group's feedback folder (Group Files → Feedback)."};
const wchar_t* const kPublic[2] = {
	L"反馈时请说明你看到了什么、发生的时间（回合数、当时屏幕上的内容）。",
	L"Also say what you saw and when (the turn, what was on screen)."};
const wchar_t* const kDefaultSummary =
	L"报告包含补丁的版本与文件校验、失败的步骤及其错误、补丁的日志与选项、游戏的显示与图形设置，以及系统信息（Windows 版本、"
	L"显卡与驱动、内存）。报告不含存档、用户名、计算机名和 Steam id。";
const wchar_t* const kDump =
	L"报告还包含补丁服务器进程的内存转储，其中含有你当时正在玩的游戏状态。";
const wchar_t* const kReasonHead = L"游戏的 64 位服务器因以下错误停止：";   // ticket 0511
const char* const kStageOffSwitch = "off-switch";   // ticket 0635: proxy_rt.cpp OffD33NoPlay's stage
const char* const kStageExeBuild = "exe-build";     // ticket 0588: proxy_rt.cpp's EXE-build gate (an unsupported build)
const char* const kStageSaveMods = "save-mods";     // ticket 0681: proxy_rt.cpp, the server's code save-mod-mismatch
const char* const kStageFallbackDll = "fallback-dll";  // ticket 0721: proxy_rt.cpp BootOff, the 32-bit DLL not loaded
const char* const kStageNotDx11 = "exe-not-dx11";      // ticket 0863: proxy_session.cpp DecideBoot, the DX9 or Touch EXE
// Ticket 0863 (fork issue #11): the game was started in its DirectX 9 or Touch version, where the patch does not run.
// Not a failure: the popup's first line says so, nothing is changed, and there is no Remove button.
const wchar_t* const kNotDx11Head =
	L"64 位补丁只在《文明 5》的 DirectX 11 版本中运行，而本局游戏是用其他版本启动的。这不是补丁的故障，也没有做任何修改："
	L"补丁保持开启。";
// Ticket 0681: the popup's first line for a save made with other mods (the server's summary line follows it); nothing
// technical before it (MC #10855): the server's reason goes after the summary as its details.
const wchar_t* const kSaveModsHead =
	L"这个存档所用的模组与当前启用的模组不同，因此游戏无法载入；这不是 64 位补丁的故障，补丁保持开启。";
const wchar_t* const kRemoveLabel = L"移除 64 位补丁";   // D240 (ticket 0682): the failed popup's opt-in off switch
// D240 (ticket 0682, MC #10736): the exe-build stage keeps the switch-off, and its popup says why.
const wchar_t* const kExeBuildHead =
	L"补丁的 64 位部分失败，游戏已结束。当前补丁版本不支持这个游戏版本，因此补丁无法保持开启：每次启动都会以同样方式结束。";
const DWORD kDefaultDeadlineS = 180;

// Ticket 0811: how to put config.ini right by hand when the side file is lost (the Remove button's line and stage
// off-switch's). On writes 1 into all our keys; the game's own values are 0 for all but the stock-off pair, which the
// game ships at 1 (proxy_session_keys.h). Until 2026-11-26 the text told the player to set every key to 1, which left
// six of the game's render systems off in the plain game. Built from the one key list so that it follows it.
std::wstring ConfigByHandText()
{
	static const char* const keys[] = {SP64_D33_KEYS_A2};
	static const char* const stockOff[] = {SP64_STOCK_OFF_KEYS};
	std::vector<std::wstring> zero, one;
	for (size_t k = 0; k < sizeof(keys) / sizeof(keys[0]); ++k)
	{
		bool so = false;
		for (size_t j = 0; j < sizeof(stockOff) / sizeof(stockOff[0]); ++j)
			if (!strcmp(keys[k], stockOff[j])) so = true;
		std::wstring w;
		for (const char* c = keys[k]; *c; ++c) w += (wchar_t)(unsigned char)*c;
		(so ? one : zero).push_back(w);
	}
	struct Joiner
	{
		static std::wstring Join(const std::vector<std::wstring>& v)
		{
			std::wstring r;
			for (size_t i = 0; i < v.size(); ++i)
				r += (i == 0 ? L"" : (i + 1 == v.size() ? L" 和 " : L"、")) + v[i];
			return r;
		}
	};
	return L"把 config.ini 的 [DisableSystems] 中 " + Joiner::Join(zero) +
	       L" 手动改回 0（游戏自己的值），把 " + Joiner::Join(one) +
	       L" 保持为 1；或者删除 config.ini，让游戏下次启动时重写。";
}

std::wstring Widen(const std::string& s)
{
	if (s.empty()) return std::wstring();
	int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), NULL, 0);
	UINT cp = CP_UTF8;
	if (n <= 0)
	{
		cp = CP_ACP;  // not UTF-8: the system code page (Notepad's ANSI)
		n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), NULL, 0);
	}
	std::wstring w(n > 0 ? n : 0, L'\0');
	if (n > 0) MultiByteToWideChar(cp, cp == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0, s.data(), (int)s.size(), &w[0], n);
	return w;
}

std::string ToUtf8(const std::wstring& w)
{
	if (w.empty()) return std::string();
	int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
	std::string s(n > 0 ? n : 0, '\0');
	if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, NULL, NULL);
	return s;
}

std::wstring Num(unsigned long n)
{
	wchar_t b[32];
	_snwprintf_s(b, 32, _TRUNCATE, L"%lu", n);
	return b;
}

// Reads a file; with stripBom a UTF-8 byte-order mark is dropped. False when it cannot be opened.
bool ReadSmallFile(const std::wstring& path, std::string* out, bool stripBom = true)
{
	out->clear();
	HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
	                       FILE_ATTRIBUTE_NORMAL, NULL);
	if (h == INVALID_HANDLE_VALUE) return false;
	char buf[4096];
	DWORD got = 0;
	while (out->size() < 1024 * 1024 && ReadFile(h, buf, sizeof(buf), &got, NULL) && got > 0) out->append(buf, got);
	CloseHandle(h);
	if (stripBom && out->size() >= 3 && (unsigned char)(*out)[0] == 0xEF && (unsigned char)(*out)[1] == 0xBB &&
	    (unsigned char)(*out)[2] == 0xBF)
		out->erase(0, 3);
	return true;
}

bool WriteAtomic(const std::wstring& path, const std::string& data, std::wstring* err)
{
	DWORD attr = GetFileAttributesW(path.c_str());
	if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY))
	{
		*err = L"read-only: " + path;
		return false;
	}
	std::wstring tmp = path + L".vp64tmp";
	HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (h == INVALID_HANDLE_VALUE)
	{
		*err = L"cannot create " + tmp + L" (Windows error " + Num(GetLastError()) + L")";
		return false;
	}
	DWORD put = 0;
	BOOL ok = data.empty() || WriteFile(h, data.data(), (DWORD)data.size(), &put, NULL);
	ok = ok && FlushFileBuffers(h);
	CloseHandle(h);
	if (!ok || put != (DWORD)data.size() ||
	    !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		DWORD e = GetLastError();
		DeleteFileW(tmp.c_str());
		*err = L"cannot write " + path + L" (Windows error " + Num(e) + L")";
		return false;
	}
	return true;
}

std::string Trim(const std::string& s)
{
	size_t b = 0, e = s.size();
	while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r')) ++b;
	while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r')) --e;
	return s.substr(b, e - b);
}

// ---- sp64proxy.ini: flat key=value lines as proxy_rt_logic.cpp ParseSettings reads them (; and # comments, keys exact,
// a value in double quotes loses them; the first line of a key counts) ---------------------------------------------
bool IniGet(const std::wstring& ini, const char* key, std::string* value)
{
	std::string t;
	if (!ReadSmallFile(ini, &t)) return false;
	size_t pos = 0;
	while (pos <= t.size())
	{
		size_t e = t.find('\n', pos);
		if (e == std::string::npos) e = t.size();
		std::string line = Trim(t.substr(pos, e - pos));
		pos = e + 1;
		if (line.empty() || line[0] == '#' || line[0] == ';') continue;
		size_t eq = line.find('=');
		if (eq == std::string::npos || Trim(line.substr(0, eq)) != key) continue;
		std::string v = Trim(line.substr(eq + 1));
		if (v.size() >= 2 && v[0] == '"' && v[v.size() - 1] == '"') v = v.substr(1, v.size() - 2);
		*value = v;
		return true;
	}
	return false;
}

// Sets key=value (value NULL: removes every line of the key). The first line of the key is replaced in place (its line
// end kept); later lines of the same key are removed; a missing key is appended with the file's line end. Every other
// byte stays. The file must exist.
bool IniSet(const std::wstring& ini, const char* key, const char* value, std::wstring* err)
{
	std::string t;
	if (!ReadSmallFile(ini, &t, false))
	{
		*err = L"no options file at " + ini;
		return false;
	}
	std::string eol = "\r\n";
	size_t nl = t.find('\n');
	if (nl != std::string::npos) eol = (nl > 0 && t[nl - 1] == '\r') ? "\r\n" : "\n";
	std::string out;
	bool done = false;
	size_t pos = 0;
	while (pos < t.size())
	{
		size_t e = t.find('\n', pos);
		size_t next = e == std::string::npos ? t.size() : e + 1;
		size_t end = e == std::string::npos ? t.size() : ((e > pos && t[e - 1] == '\r') ? e - 1 : e);
		std::string line = t.substr(pos, end - pos);
		std::string tl = Trim(line);
		bool hit = false;
		if (!tl.empty() && tl[0] != '#' && tl[0] != ';')
		{
			size_t eq = tl.find('=');
			hit = eq != std::string::npos && Trim(tl.substr(0, eq)) == key;
		}
		if (!hit) out.append(t, pos, next - pos);
		else if (value && !done)
		{
			out += std::string(key) + "=" + value;
			out.append(t, end, next - end);
			done = true;
		}
		pos = next;
	}
	if (value && !done)
	{
		if (!out.empty() && out[out.size() - 1] != '\n') out += eol;
		out += std::string(key) + "=" + value + eol;
	}
	if (out == t) return true;
	return WriteAtomic(ini, out, err);
}

std::wstring FirstLine(const std::wstring& file)
{
	std::string t;
	if (!ReadSmallFile(file, &t)) return std::wstring();
	size_t e = t.find('\n');
	return Widen(Trim(t.substr(0, e == std::string::npos ? t.size() : e)));
}

// Issue 0361: the failure's stage as the proxy wrote it (proxy_report.cpp): the "stage: " line of report.txt's [failure]
// section, else the "(<stage>: <code>)" of popup-summary.txt's first line ("The 64-bit part of the patch failed (...)");
// empty when neither names one (no report, an older proxy's folder).
std::string ReportStage(const std::wstring& dir)
{
	std::string t;
	if (ReadSmallFile(dir + L"\\report.txt", &t))
	{
		bool failure = false;
		size_t pos = 0;
		while (pos < t.size())
		{
			size_t e = t.find('\n', pos);
			if (e == std::string::npos) e = t.size();
			std::string line = Trim(t.substr(pos, e - pos));
			pos = e + 1;
			if (!line.empty() && line[0] == '[') failure = line == "[failure]";
			else if (failure && line.compare(0, 6, "stage:") == 0) return Trim(line.substr(6));
		}
	}
	if (ReadSmallFile(dir + L"\\popup-summary.txt", &t))
	{
		size_t e = t.find('\n');
		std::string line = t.substr(0, e == std::string::npos ? t.size() : e);
		const char* const kHead = "The 64-bit part of the patch failed (";
		if (line.compare(0, strlen(kHead), kHead) == 0)
		{
			size_t c = line.find(':', strlen(kHead));
			if (c != std::string::npos) return Trim(line.substr(strlen(kHead), c - strlen(kHead)));
		}
	}
	return std::string();
}

// Ticket 0511: the server's own reason for its end as the proxy wrote it (proxy_report.cpp, ServerReason): the
// "server's reason: " line of report.txt's [failure] section; empty when there is none (no reason from the server, an
// older proxy's folder, no report.txt). Clipped to kReasonShown characters.
const size_t kReasonShown = 700;
std::wstring ReportServerReason(const std::wstring& dir)
{
	std::string t;
	if (!ReadSmallFile(dir + L"\\report.txt", &t)) return std::wstring();
	static const char kKey[] = "server's reason:";
	bool failure = false;
	size_t pos = 0;
	while (pos < t.size())
	{
		size_t e = t.find('\n', pos);
		if (e == std::string::npos) e = t.size();
		std::string line = Trim(t.substr(pos, e - pos));
		pos = e + 1;
		if (!line.empty() && line[0] == '[') failure = line == "[failure]";
		else if (failure && line.compare(0, sizeof(kKey) - 1, kKey) == 0)
		{
			std::wstring why = Widen(Trim(line.substr(sizeof(kKey) - 1)));
			if (why.size() > kReasonShown) why = why.substr(0, kReasonShown) + L" [...]";
			return why;
		}
	}
	return std::wstring();
}

bool HasDump(const std::wstring& dir)
{
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW((dir + L"\\*.dmp").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return false;
	bool any = false;
	do
	{
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) any = true;
	} while (!any && FindNextFileW(h, &fd));
	FindClose(h);
	return any;
}

std::wstring FullPath(const std::wstring& p)
{
	wchar_t buf[MAX_PATH * 4];
	DWORD n = GetFullPathNameW(p.c_str(), MAX_PATH * 4, buf, NULL);
	if (n == 0 || n >= MAX_PATH * 4) return p;
	std::wstring s(buf);
	while (s.size() > 3 && (s[s.size() - 1] == L'\\' || s[s.size() - 1] == L'/')) s.erase(s.size() - 1);
	return s;
}

std::wstring ExeDir()
{
	wchar_t buf[MAX_PATH * 4];
	DWORD n = GetModuleFileNameW(NULL, buf, MAX_PATH * 4);
	std::wstring s(buf, n < MAX_PATH * 4 ? n : 0);
	size_t k = s.find_last_of(L"\\/");
	return k == std::wstring::npos ? std::wstring(L".") : s.substr(0, k);
}

bool IsDir(const std::wstring& p)
{
	DWORD a = GetFileAttributesW(p.c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

void Out(const std::wstring& w)
{
	std::string s = ToUtf8(w) + "\n";
	fwrite(s.data(), 1, s.size(), stdout);
	fflush(stdout);
}

std::wstring Join(const std::vector<std::string>& v)
{
	std::string s;
	for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + v[i];
	return Widen(s.empty() ? std::string("(none)") : s);
}

// <report>\helper.log: one line per step of `failed`, appended (the report folder is the proxy's; nothing else in it
// is touched).
struct Log
{
	std::wstring path;
	void operator()(const std::wstring& line) const
	{
		Out(L"失败: " + line);
		if (path.empty()) return;
		SYSTEMTIME st;
		GetLocalTime(&st);
		wchar_t ts[40];
		_snwprintf_s(ts, 40, _TRUNCATE, L"%04u-%02u-%02u %02u:%02u:%02u ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
		             st.wSecond);
		std::string s = ToUtf8(ts + line) + "\r\n";
		HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (h == INVALID_HANDLE_VALUE) return;
		DWORD put = 0;
		WriteFile(h, s.data(), (DWORD)s.size(), &put, NULL);
		CloseHandle(h);
	}
};

// ---- on / off / status ---------------------------------------------------------------------------------------------
// The one switch (issue 0030, the MC's ruling of 2026-11-16): on and off set config.ini's D33 keys AND SP64Options.ini's
// [Renderer] ServerRenderer together, so that no player reaches config.ini in D33 with ServerRenderer = 0 (a game with no
// terrain). opt is the options file (cfgini::OptionsIniPath unless --vp64-options names it).
//
// on: sp64proxy.ini must exist and be writable before anything changes. ServerRenderer = 1 is written first (alone it is
// harmless: the server draws, the EXE draws too), then config.ini; if config.ini fails, ServerRenderer is put back; if
// mode=on cannot be written afterwards, both are put back (Off) so that D33 never stays with a proxy that would boot the
// 32-bit DLL.
bool DoOn(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt, std::wstring* msg)
{
	std::string probe;
	DWORD a = GetFileAttributesW(ini.c_str());
	if (!ReadSmallFile(ini, &probe, false) || (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY)))
	{
		*msg = L"no writable options file at " + ini + L" (the patch is not installed there); config.ini not changed";
		return false;
	}
	cfgini::Result ro = cfgini::RendererOn(opt);
	if (!ro.ok)
	{
		*msg = L"SP64Options.ini: " + Widen(ro.error) + L"; config.ini not changed";
		return false;
	}
	cfgini::Result r = cfgini::On(cfg);
	if (!r.ok)
	{
		*msg = L"config.ini: " + Widen(r.error);
		if (!ro.keys.empty())
		{
			cfgini::Result back = cfgini::RendererOff(opt);
			*msg += back.ok ? L"; SP64Options.ini put back" : L"; SP64Options.ini could NOT be put back: " + Widen(back.error);
		}
		return false;
	}
	std::wstring err;
	if (!IniSet(ini, "mode", "on", &err) || !IniSet(ini, "failed", NULL, &err))
	{
		cfgini::Result back = cfgini::Off(cfg);
		cfgini::Result oback = cfgini::RendererOff(opt);
		*msg = L"options file: " + err + (back.ok ? L"; config.ini put back" : L"; config.ini could NOT be put back: " +
		                                                                        Widen(back.error)) +
		       (oback.ok ? L"; SP64Options.ini put back" : L"; SP64Options.ini could NOT be put back: " + Widen(oback.error));
		return false;
	}
	*msg = L"config.ini " + cfg + L": keys written " + Join(r.keys) + L"; SP64Options.ini " + opt + L": " +
	       (ro.keys.empty() ? L"ServerRenderer = 1 already" : L"ServerRenderer = 1 written") + L"; " + ini +
	       L": mode=on, failed cleared";
	return true;
}

// off's SP64Options.ini part (issue 0030): one message part; false when the file could not be put back.
bool DoOffOptions(const std::wstring& opt, std::wstring* msg)
{
	cfgini::Result r = cfgini::RendererOff(opt);
	if (!r.ok) *msg = L"SP64Options.ini: FAILED: " + Widen(r.error);
	else
	{
		*msg = L"SP64Options.ini " + opt + L": " + (r.keys.empty() ? std::wstring(L"nothing to put back") :
		                                            L"put back " + Join(r.keys));
		if (!r.note.empty()) *msg += L" (" + Widen(r.note) + L")";
	}
	return r.ok;
}

// untouched (may be null): set when there was no usable side file and config.ini was left as it is (issue 0378); the
// message then names the case instead of the restored keys.
bool DoOffConfig(const std::wstring& cfg, std::wstring* msg, bool* untouched = NULL)
{
	cfgini::Result r = cfgini::Off(cfg);
	if (untouched) *untouched = r.ok && !r.note.empty();
	if (!r.ok) *msg = L"config.ini: " + Widen(r.error);
	else if (!r.note.empty()) *msg = L"config.ini " + cfg + L": " + Widen(r.note);
	else *msg = L"config.ini " + cfg + L": restored " + Join(r.keys);
	return r.ok;
}

int CmdOn(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt)
{
	std::wstring m;
	bool ok = DoOn(cfg, ini, opt, &m);
	Out(std::wstring(ok ? L"on: ok: " : L"on: FAILED: ") + m);
	return ok ? 0 : 1;
}

// off: config.ini first; if it cannot be restored nothing else changes (D33 with the 32-bit DLL would draw no terrain).
// Then SP64Options.ini; if that fails, mode=off is still written (ServerRenderer means nothing to a mode=off start) and
// the result is a failure. *msg is the whole message without a head; *untouched as DoOffConfig's (may be null). True ok.
// Used by the off verb and by the failed popup's "Remove 64bit patch" (D240, ticket 0682).
bool DoOff(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt, std::wstring* msg,
           bool* untouched = NULL)
{
	std::wstring m;
	if (!DoOffConfig(cfg, &m, untouched))
	{
		*msg = m + L"; SP64Options.ini and the options file are left as they are";
		return false;
	}
	std::wstring om;
	bool optOk = DoOffOptions(opt, &om);
	m += L"; " + om;
	std::wstring err;
	DWORD a = GetFileAttributesW(ini.c_str());
	if (a == INVALID_FILE_ATTRIBUTES)
	{
		*msg = m + L"; no options file at " + ini + L" (the patch is off without one)";
		return optOk;
	}
	if (!IniSet(ini, "mode", "off", &err))
	{
		*msg = m + L"; options file: " + err;
		return false;
	}
	*msg = m + L"; " + ini + L": mode=off";
	return optOk;
}

int CmdOff(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt)
{
	std::wstring m;
	bool ok = DoOff(cfg, ini, opt, &m);
	Out(std::wstring(ok ? L"off: ok: " : L"off: FAILED: ") + m);
	return ok ? 0 : 1;
}

// ---- ticket 0872: the grey world (known-crash-causes K15) ------------------------------------------------------------
// config.ini keeps the patch's settings (D33) while the game loads another DLL than the patch's proxy: every game then
// shows a grey or flat dark red map without terrain, and nothing of the patch runs to say so. The helper sits beside the
// proxy, so it can look: (1) is the DLL beside it still the proxy (shell_composite.sha256's "proxy" line, the manifest the
// proxy itself checks, proxy_shell.cpp; without it, the same bytes as the kept CvGameCore_Expansion2_x86.dll mean Vox
// Populi's DLL is back in the proxy's place: Super Power installed again over the patch); (2) is another
// CvGameCore_Expansion2.dll under the player's MODS folder (Super Power also in MODS beside the modpack form, a second
// copy, a mod with a DLL of its own): when the mods holding it are activated, the game loads that DLL instead [I:
// 0860's finding 4]. Read only; SHA-256 through bcrypt.dll by name (the helper's imports stay kernel32, user32, gdi32,
// shell32, as SystemLines' advapi32).
const wchar_t* const kGameDll = L"CvGameCore_Expansion2.dll";

bool Sha256OfFile(const std::wstring& path, std::string* hex)
{
	typedef LONG(WINAPI * OpenAlgFn)(void**, const wchar_t*, const wchar_t*, ULONG);
	typedef LONG(WINAPI * CreateHashFn)(void*, void**, unsigned char*, ULONG, unsigned char*, ULONG, ULONG);
	typedef LONG(WINAPI * HashDataFn)(void*, unsigned char*, ULONG, ULONG);
	typedef LONG(WINAPI * FinishHashFn)(void*, unsigned char*, ULONG, ULONG);
	typedef LONG(WINAPI * DestroyHashFn)(void*);
	typedef LONG(WINAPI * CloseAlgFn)(void*, ULONG);
	hex->clear();
	HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
	                       FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	if (h == INVALID_HANDLE_VALUE) return false;
	HMODULE bc = LoadLibraryW(L"bcrypt.dll");
	OpenAlgFn openAlg = bc ? (OpenAlgFn)GetProcAddress(bc, "BCryptOpenAlgorithmProvider") : NULL;
	CreateHashFn createHash = bc ? (CreateHashFn)GetProcAddress(bc, "BCryptCreateHash") : NULL;
	HashDataFn hashData = bc ? (HashDataFn)GetProcAddress(bc, "BCryptHashData") : NULL;
	FinishHashFn finishHash = bc ? (FinishHashFn)GetProcAddress(bc, "BCryptFinishHash") : NULL;
	DestroyHashFn destroyHash = bc ? (DestroyHashFn)GetProcAddress(bc, "BCryptDestroyHash") : NULL;
	CloseAlgFn closeAlg = bc ? (CloseAlgFn)GetProcAddress(bc, "BCryptCloseAlgorithmProvider") : NULL;
	void* alg = NULL;
	void* hash = NULL;
	bool ok = false;
	std::vector<unsigned char> buf(1 << 16);
	unsigned char out[32];
	if (openAlg && createHash && hashData && finishHash && destroyHash && closeAlg &&
	    openAlg(&alg, L"SHA256", NULL, 0) == 0 && createHash(alg, &hash, NULL, 0, NULL, 0, 0) == 0)
	{
		ok = true;
		for (;;)
		{
			DWORD got = 0;
			if (!ReadFile(h, &buf[0], (DWORD)buf.size(), &got, NULL) || (got && hashData(hash, &buf[0], got, 0) != 0))
			{
				ok = false;
				break;
			}
			if (got == 0) break;
		}
		ok = ok && finishHash(hash, out, 32, 0) == 0;
	}
	if (ok)
	{
		char b[3];
		for (int i = 0; i < 32; ++i)
		{
			_snprintf_s(b, 3, _TRUNCATE, "%02x", out[i]);
			*hex += b;
		}
	}
	if (hash) destroyHash(hash);
	if (alg) closeAlg(alg, 0);
	if (bc) FreeLibrary(bc);
	CloseHandle(h);
	return ok;
}

bool FileThere(const std::wstring& p)
{
	DWORD a = GetFileAttributesW(p.c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// shell_composite.sha256's "proxy <64 hex>" line (proxy/tools/shell_manifest.py's format), lower case; "" when none.
std::string ManifestProxySha(const std::wstring& manifest)
{
	std::string text;
	if (!ReadSmallFile(manifest, &text)) return std::string();
	size_t at = 0;
	while (at < text.size())
	{
		size_t nl = text.find('\n', at);
		if (nl == std::string::npos) nl = text.size();
		const std::string line = Trim(text.substr(at, nl - at));
		at = nl + 1;
		if (line.compare(0, 6, "proxy ") != 0 && line.compare(0, 6, "proxy\t") != 0) continue;
		std::string h = Trim(line.substr(6));
		if (h.size() != 64) return std::string();
		for (size_t i = 0; i < h.size(); ++i)
		{
			char c = h[i];
			if (c >= 'A' && c <= 'F') h[i] = (char)(c - 'A' + 'a');
			else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return std::string();
		}
		return h;
	}
	return std::string();
}

// Every CvGameCore_Expansion2.dll in dir and its sub-folders down to depth levels (no links followed), except in the
// folder skip; at most 32.
void FindGameDlls(const std::wstring& dir, int depth, const std::wstring& skip, std::vector<std::wstring>* out)
{
	if (out->size() >= 32) return;
	if (_wcsicmp(FullPath(dir).c_str(), skip.c_str()) != 0 && FileThere(dir + L"\\" + kGameDll))
		out->push_back(dir + L"\\" + kGameDll);
	if (depth <= 0) return;
	std::vector<std::wstring> subs;
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
		    wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
			subs.push_back(fd.cFileName);
	while (FindNextFileW(h, &fd));
	FindClose(h);
	std::sort(subs.begin(), subs.end());
	for (size_t i = 0; i < subs.size(); ++i) FindGameDlls(dir + L"\\" + subs[i], depth - 1, skip, out);
}

struct GameDll
{
	std::vector<std::wstring> lines;  // what was found, one fact per line
	std::wstring warning;             // the plain message for the player; empty when the game will load the proxy
	GameDll() {}
};

// self: the helper's folder (the proxy's); cfg: config.ini (its folder holds MODS); patchOn: config.ini holds the
// patch's settings (on or partial), the only state in which a DLL that is not the proxy draws the grey world.
GameDll CheckGameDll(const std::wstring& self, const std::wstring& cfg, bool patchOn)
{
	GameDll g;
	const std::wstring here = FullPath(self);
	const std::wstring dll = here + L"\\" + kGameDll;
	const std::wstring kept = here + L"\\CvGameCore_Expansion2_x86.dll";
	std::string dllSha, keptSha;
	const bool haveKept = FileThere(kept) && Sha256OfFile(kept, &keptSha);
	const std::string want = ManifestProxySha(here + L"\\shell_composite.sha256");
	bool notProxy = false;
	if (!FileThere(dll))
		g.lines.push_back(L"游戏 DLL: " + here + L" 中没有(游戏无法从这个文件夹加载补丁)");
	else if (!Sha256OfFile(dll, &dllSha))
		g.lines.push_back(L"游戏 DLL: " + dll + L" 无法读取(Windows 错误 " + Num(GetLastError()) + L")");
	else if (!want.empty() && dllSha == want)
		g.lines.push_back(L"游戏 DLL: " + dll + L" 是补丁的代理(SHA-256 " + Widen(dllSha.substr(0, 16)) +
		                  L"...，与 shell_composite.sha256 记录一致)");
	else if (!want.empty())
	{
		notProxy = true;
		g.lines.push_back(L"游戏 DLL: " + dll + L" 不是补丁的代理(SHA-256 " + Widen(dllSha.substr(0, 16)) +
		                  L"...，shell_composite.sha256 记录为 " + Widen(want.substr(0, 16)) + L"...)" +
		                  (haveKept && dllSha == keptSha ? L"；它正是保留的旧 32 位 DLL 的字节" : L""));
	}
	else if (haveKept && dllSha == keptSha)
	{
		notProxy = true;
		g.lines.push_back(L"游戏 DLL: " + dll + L" 不是补丁的代理：它正是保留的旧 32 位 DLL "
		                  L"CvGameCore_Expansion2_x86.dll 的字节(SHA-256 " + Widen(dllSha.substr(0, 16)) + L"...)");
	}
	else
		g.lines.push_back(L"游戏 DLL: " + dll + L"(SHA-256 " + Widen(dllSha.substr(0, 16)) +
		                  L"...）未校验：helper 旁边没有 shell_composite.sha256 来指明代理");
	// other game DLLs under the player's MODS folder (the folder of config.ini: My Games)
	std::wstring mods;
	{
		const size_t k = cfg.find_last_of(L"\\/");
		if (k != std::wstring::npos) mods = FullPath(cfg.substr(0, k) + L"\\MODS");
	}
	std::vector<std::wstring> others;
	if (!mods.empty() && IsDir(mods)) FindGameDlls(mods, 2, here, &others);
	for (size_t i = 0; i < others.size(); ++i)
	{
		std::string s;
		const bool same = haveKept && Sha256OfFile(others[i], &s) && s == keptSha;
		g.lines.push_back(L"MODS 里也有游戏 DLL: " + others[i] +
		                  (same ? L"(与补丁旁保留的旧 32 位 DLL 字节相同)" : L""));
	}
	if (others.empty()) g.lines.push_back(L"MODS 里也有游戏 DLL: 无" + (mods.empty() ? L"" : L" (" + mods + L")"));
	if (!patchOn) return g;
	const std::wstring off = L" 或者关闭补丁：关闭游戏，然后在 " + here +
	                         L" 中运行 \"sp64helper.exe off\"(它会恢复你自己的游戏设置)。";
	if (notProxy)
		g.warning = L"游戏 DLL 在 " + here + L" 中已不是补丁的：很可能是 Super Power 又覆盖安装到了补丁上。"
		            L"只要 config.ini 仍是补丁的设置，每局游戏都会显示没有地形的灰色/平板红色地图。"
		            L"请在 Super Power 之后再运行一次补丁安装程序(它会先恢复你自己的设置)。" + off;
	else if (!others.empty())
	{
		const bool inMods = !mods.empty() && here.size() > mods.size() && _wcsnicmp(here.c_str(), mods.c_str(), mods.size()) == 0 &&
		                    here[mods.size()] == L'\\';
		g.warning = L"你的 MODS 文件夹里还有另一个游戏 DLL（" + others[0] +
		            (others.size() > 1 ? L" 以及另外 " + Num((unsigned long)(others.size() - 1)) + L" 个" : std::wstring()) +
		            L"）。当承载它的模组被启用时，游戏会加载那个 DLL 而不是补丁的，每局游戏都会显示没有地形的灰色/平板红色地图，"
		            L"而 config.ini 仍保持补丁的设置。" +
		            (inMods ? L"请在 MODS 中只保留一个 Super Power，并只启用那个。"
		                    : L"如果 Super Power 是 modpack，请不要在 MODS 中启用任何东西：从主菜单开始游戏，而不是从 Mods 菜单，"
		                      L"或者删除 MODS 中的副本。") +
		            off;
	}
	return g;
}

// ---- ticket 0877: overlays (fork issue #14: with RivaTuner Statistics Server running the world stays grey) ---------
// What the helper can see from outside the game: the known overlay programs running now (VpOverlays::RunningPrograms)
// and the compositor's own LOUD overlay lines in shell_composite.log (the last game: RTSS's hook module found in the
// EXE's process, a Present hook taken over). The warning names RTSS for the player, with the way out.
struct OverlayCheck
{
	std::string programs;                 // the "overlay programs running: ..." line, with its line end
	std::vector<std::string> shellLines;  // up to 4 distinct "LOUD: overlay" lines of the last game's shell_composite.log
	std::wstring warning;                 // the player's message; empty when no grave overlay is seen
};
OverlayCheck CheckOverlays(const std::wstring& compositeLog);
std::wstring CompositeLogPath(const std::wstring& self, const std::wstring& cfg);

int CmdStatus(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt)
{
	cfgini::Result d;
	cfgini::State cst = cfgini::Status(cfg, &d);
	const wchar_t* names[] = {L"off", L"on", L"partial", L"nofile"};
	Out(std::wstring(L"status: config.ini ") + names[(int)cst] + L" (" + cfg + L")");
	if (!d.keys.empty()) Out(L"status: 有差异的键: " + Join(d.keys));
	if (!d.error.empty()) Out(L"status: 注意: " + Widen(d.error));
	// issue 0030: the switch's second file
	cfgini::Result od;
	cfgini::State ost = cfgini::RendererStatus(opt, &od);
	std::string otext;
	bool odec = false;
	int ov = ReadSmallFile(opt, &otext, false) ? cfgini::RendererValue(otext, &odec) : 0;
	Out(std::wstring(L"status: SP64Options.ini ") + names[(int)ost] + L" (" + opt + L"): ServerRenderer = " + Num(ov) +
	    (odec ? L"" : L"（默认）"));
	if (!od.error.empty()) Out(L"status: SP64Options.ini 注意: " + Widen(od.error));
	// the switch as a whole: on or off only when both files agree
	cfgini::State st = cst == cfgini::State::NoFile ? cst
	                   : cst == ost                 ? cst
	                                                : cfgini::State::Partial;
	if (st != cst) Out(std::wstring(L"status: 开关 ") + names[(int)st] + L"（config.ini 与 SP64Options.ini 不一致）");
	std::string mode, failed, logs, level;
	bool have = GetFileAttributesW(ini.c_str()) != INVALID_FILE_ATTRIBUTES;
	if (!have) Out(L"status: 选项文件: 不存在于 " + ini);
	else
	{
		Out(L"status: 模式: " + (IniGet(ini, "mode", &mode) ? Widen(mode) : std::wstring(L"（未设置）")));
		Out(L"status: 失败标志: " + (IniGet(ini, "failed", &failed) ? Widen(failed) : std::wstring(L"（未设置）")));
		std::wstring logState;
		if (IniGet(ini, "dll_log_level", &level))
		{
			if (level == "low") logState = L"低量诊断（默认）";
			else if (level == "full") logState = L"完整调试（写入量大）";
			else if (level == "off") logState = L"已关闭";
			else logState = L"无效值（按 off）";
		}
		else if (IniGet(ini, "dll_logs", &logs))
			logState = logs == "1" ? L"旧版 dll_logs=1（完整调试）" : L"旧版 dll_logs=0（关闭）";
		else
			logState = L"（未设置，按 off）";
		Out(L"status: 日志记录: " + logState);
		std::string cfgLog;
		if (IniGet(cfg, "LoggingEnabled", &cfgLog) && cfgLog == "1")
			Out(L"status: 日志记录: config.ini LoggingEnabled=1 会强制完整日志");
	}
	// ticket 0872: the DLL the game would load (K15's grey world); lines only, the exit code stays the switch's
	const GameDll g = CheckGameDll(ExeDir(), cfg, cst == cfgini::State::On || cst == cfgini::State::Partial);
	for (size_t i = 0; i < g.lines.size(); ++i) Out(L"status: " + g.lines[i]);
	if (!g.warning.empty()) Out(L"status: 警告: " + g.warning);
	// ticket 0877: overlays (lines only, the exit code stays the switch's)
	const OverlayCheck oc = CheckOverlays(CompositeLogPath(ExeDir(), cfg));
	std::string pl = oc.programs;
	if (!pl.empty() && pl[pl.size() - 1] == '\n') pl.erase(pl.size() - 1);
	Out(L"status: " + Widen(pl));
	for (size_t i = 0; i < oc.shellLines.size(); ++i) Out(L"status: 上一局(shell_composite.log): " + Widen(oc.shellLines[i]));
	if (!oc.warning.empty()) Out(L"status: 警告: " + oc.warning);
	switch (st)
	{
	case cfgini::State::Off: return 0;
	case cfgini::State::On: return 3;
	case cfgini::State::Partial: return 4;
	default: return 5;
	}
}

// ---- visual-additions on / off / status (ticket 4931) ------------------------------------------------------------
// The installer's one line (docs/extras/flags-and-messages-design.md 1.7, proposal 4.1): [Extras] EnableVisualAdditions.
// on writes 1 (nothing when a line already decides 1), off writes 0 (likewise), status prints the value the options parser
// would take and whether a line decides it. Never a feature flag, never ServerRenderer, no side file. Exit 0 ok, 1 failed
// (nothing changed), 2 usage.
int CmdVisualAdditions(const std::wstring& sub, const std::wstring& opt)
{
	const char* const key = cfgini::kVisualAdditionsKey;
	if (sub == L"status")
	{
		std::string t;
		const bool have = ReadSmallFile(opt, &t, false);
		if (have && t.size() >= 2 && ((unsigned char)t[0] == 0xFF && (unsigned char)t[1] == 0xFE ||
		                              (unsigned char)t[0] == 0xFE && (unsigned char)t[1] == 0xFF))
		{
			Out(L"visual-additions: FAILED: " + opt + L" is saved as UTF-16; save it as UTF-8 or ANSI");
			return 1;
		}
		bool dec = false;
		const int v = have ? cfgini::OptionValue(t, key, cfgini::kVisualAdditionsMin, cfgini::kVisualAdditionsMax,
		                                         cfgini::kVisualAdditionsDefault, &dec)
		                   : cfgini::kVisualAdditionsDefault;
		Out(L"visual-additions: status: " + Widen(key) + L" = " + Num((unsigned long)v) +
		    (dec ? L" (a line in " + opt + L" decides it)"
		         : have ? L" (default: no line of it in " + opt + L")" : L" (default: no file " + opt + L")") +
		    (v ? L": visual additions on" : L": visual additions off"));
		return 0;
	}
	const int want = sub == L"on" ? 1 : 0;
	cfgini::Result r = cfgini::SetOptionLine(opt, cfgini::kExtrasSection, key, want);
	if (!r.ok)
	{
		Out(L"visual-additions " + sub + L": FAILED: " + Widen(r.error));
		return 1;
	}
	Out(L"visual-additions " + sub + L": ok: " + opt + L": " + Widen(key) + L" = " + Num((unsigned long)want) +
	    (r.keys.empty() ? L" already" : L" written"));
	return 0;
}

// ---- the popup -----------------------------------------------------------------------------------------------------
struct Popup
{
	std::wstring report;      // full path
	bool reportExists;
	bool remove;              // "Remove 64bit patch" offered (D240, ticket 0682: failed, the patch stayed on)
	bool removed;             // it was pressed and off succeeded
	std::wstring cfg, ini, opt;  // for remove (opt: SP64Options.ini, issue 0030)
	Log log;                  // failed: <report>\helper.log (the remove's line goes there too)
	std::vector<std::wstring> lines;
	Popup() : reportExists(false), remove(false), removed(false) {}
};

void ReportLines(Popup& p, const std::wstring& reportArg, const std::wstring& options)
{
	p.report = FullPath(reportArg);
	p.reportExists = IsDir(p.report);
	if (p.reportExists)
	{
		std::wstring sum = FirstLine(p.report + L"\\popup-summary.txt");
		// Ticket 0511: when the server named its own reason, that reason is the popup's first line, and the proxy's
		// summary (the stage and code, e.g. "server-death: PeerDied") follows as the details.
		const std::wstring why = ReportServerReason(p.report);
		// Ticket 0681: a save made with other mods keeps its plain first line; the server's reason follows the summary
		const bool saveMods = ReportStage(p.report) == kStageSaveMods;
		if (!why.empty() && !saveMods)
		{
			p.lines.insert(p.lines.begin(), std::wstring(kReasonHead) + why);
			if (!sum.empty()) sum = L"Details: " + sum;
		}
		p.lines.push_back(sum.empty() ? std::wstring(kDefaultSummary) : sum);
		if (!why.empty() && saveMods) p.lines.push_back(L"Details: " + why);
		if (HasDump(p.report)) p.lines.push_back(kDump);
		p.lines.push_back(L"Report: " + p.report);
	}
	else
	{
		p.lines.push_back(L"在 " + p.report + L" 找不到错误报告。补丁日志 sp64proxy.log 里有原因。");
	}
	std::string h;
	p.lines.push_back(IniGet(options, "handin", &h) && !h.empty() ? Widen(h) : std::wstring(kDefaultHandin[g_lang]));
	p.lines.push_back(kPublic[g_lang]);
}

void OpenFolder(const std::wstring& dir, bool noUi)
{
	if (noUi)
	{
		Out(L"open: explorer " + dir);
		return;
	}
	ShellExecuteW(NULL, L"explore", dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

const int kIdOpen = 101, kIdClose = 102, kIdRemove = 103;
Popup* g_popup = NULL;
HFONT g_font = NULL;
HWND g_edit = NULL;

// "Remove 64bit patch" (D240, ticket 0682): the off switch (DoOff), logged to helper.log; returns the line the popup adds.
std::wstring DoRemove(Popup& p, bool* ok)
{
	std::wstring m;
	bool untouched = false;
	*ok = DoOff(p.cfg, p.ini, p.opt, &m, &untouched);
	p.log(std::wstring(L"Remove 64bit patch pressed: off ") + (*ok ? L"ok: " : L"FAILED: ") + m);
	if (*ok) p.removed = true;
	if (*ok && untouched)
		return std::wstring(kRemoveLabel) + L"：补丁已关闭，但你的 config.ini 保持原样：补丁记录的你的设置 "
		       L"（sp64-config-side.ini）缺失或无法读取。" + ConfigByHandText();
	if (*ok)
		return std::wstring(kRemoveLabel) + L"：完成。补丁已关闭，你自己的设置已恢复：下次启动就是正常的 32 位游戏。"
		       L"要重新开启补丁，请运行 sp64helper.exe on（在补丁 DLL 旁边）。";
	return std::wstring(kRemoveLabel) + L" 失败：" + m + L"。如果游戏还在运行，请先关闭它，然后运行 "
	       L"sp64helper.exe off（在补丁 DLL 旁边）。";
}

void Remove(HWND button)
{
	bool ok = false;
	std::wstring add = DoRemove(*g_popup, &ok);
	int n = GetWindowTextLengthW(g_edit);
	std::vector<wchar_t> buf(n + 1);
	GetWindowTextW(g_edit, &buf[0], n + 1);
	std::wstring text = std::wstring(&buf[0]) + L"\r\n\r\n" + add;
	SetWindowTextW(g_edit, text.c_str());
	if (ok) EnableWindow(button, FALSE);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_COMMAND:
		if (LOWORD(wp) == kIdOpen && g_popup && g_popup->reportExists) OpenFolder(g_popup->report, false);
		else if (LOWORD(wp) == kIdRemove && g_popup && g_popup->remove && !g_popup->removed) Remove((HWND)lp);
		else if (LOWORD(wp) == kIdClose || LOWORD(wp) == IDCANCEL) DestroyWindow(hwnd);
		return 0;
	case WM_CLOSE:
		DestroyWindow(hwnd);
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(hwnd, msg, wp, lp);
}

int ShowWindowed(Popup& p)
{
	g_popup = &p;
	NONCLIENTMETRICSW ncm;
	ncm.cbSize = sizeof(ncm);
	if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) g_font = CreateFontIndirectW(&ncm.lfMessageFont);
	if (!g_font) g_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
	HINSTANCE inst = GetModuleHandleW(NULL);
	WNDCLASSW wc;
	ZeroMemory(&wc, sizeof(wc));
	wc.lpfnWndProc = WndProc;
	wc.hInstance = inst;
	wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512) /* IDC_ARROW */);
	wc.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32515) /* IDI_WARNING */);
	wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
	wc.lpszClassName = L"SP64HelperPopup";
	RegisterClassW(&wc);
	UINT dpi = 96;
	HDC dc = GetDC(NULL);
	if (dc)
	{
		dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY);
		ReleaseDC(NULL, dc);
	}
	const int W = MulDiv(660, dpi, 96), H = MulDiv(360, dpi, 96), m = MulDiv(12, dpi, 96), bw = MulDiv(150, dpi, 96),
	          bh = MulDiv(28, dpi, 96);
	RECT r = {0, 0, W, H};
	DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP;
	AdjustWindowRect(&r, style, FALSE);
	int ww = r.right - r.left, wh = r.bottom - r.top;
	int x = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
	HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, wc.lpszClassName, kTitle, style, x, y, ww, wh, NULL,
	                            NULL, inst, NULL);
	if (!hwnd) return 1;
	std::wstring text;
	for (size_t i = 0; i < p.lines.size(); ++i) text += (i ? L"\r\n\r\n" : L"") + p.lines[i];
	g_edit = CreateWindowExW(0, L"EDIT", text.c_str(), WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY |
	                                                       ES_AUTOVSCROLL,
	                         m, m, W - 2 * m, H - 3 * m - bh, hwnd, NULL, inst, NULL);
	std::vector<HWND> kids(1, g_edit);
	int nb = p.remove ? 3 : 2, xb = W - nb * (bw + m);
	kids.push_back(CreateWindowExW(0, L"BUTTON", L"打开文件夹", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON |
	                                                                 (p.reportExists ? 0 : WS_DISABLED),
	                               xb, H - m - bh, bw, bh, hwnd, (HMENU)(INT_PTR)kIdOpen, inst, NULL));
	if (p.remove)
	{
		xb += bw + m;
		kids.push_back(CreateWindowExW(0, L"BUTTON", kRemoveLabel, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, xb,
		                               H - m - bh, bw, bh, hwnd, (HMENU)(INT_PTR)kIdRemove, inst, NULL));
	}
	HWND close = CreateWindowExW(0, L"BUTTON", L"关闭", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
	                             W - bw - m, H - m - bh, bw, bh, hwnd, (HMENU)(INT_PTR)kIdClose, inst, NULL);
	kids.push_back(close);
	for (size_t i = 0; i < kids.size(); ++i) SendMessageW(kids[i], WM_SETFONT, (WPARAM)g_font, TRUE);
	ShowWindow(hwnd, SW_SHOWNORMAL);
	SetForegroundWindow(hwnd);
	SetFocus(close);
	MSG msg;
	while (GetMessageW(&msg, NULL, 0, 0) > 0)
	{
		if (IsDialogMessageW(hwnd, &msg)) continue;
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
	return 0;
}

void Show(Popup& p, bool noUi, const std::wstring& choice)
{
	if (!noUi)
	{
		ShowWindowed(p);
		return;
	}
	Out(std::wstring(L"popup: title: ") + kTitle);
	for (size_t i = 0; i < p.lines.size(); ++i) Out(L"popup: line: " + p.lines[i]);
	Out(std::wstring(L"popup: buttons: ") + (p.reportExists ? L"Open folder" : L"Open folder (disabled)") +
	    (p.remove ? std::wstring(L" | ") + kRemoveLabel : std::wstring()) + L" | Close");
	if (choice == L"open" && p.reportExists) OpenFolder(p.report, true);
	if (choice == L"remove" && p.remove)
	{
		bool ok = false;
		std::wstring add = DoRemove(p, &ok);
		Out(std::wstring(ok ? L"remove: off ok: " : L"remove: off FAILED: ") + add);
	}
	Out(L"popup: closed");
}

// ---- failed --------------------------------------------------------------------------------------------------------
int CmdFailed(DWORD pid, const std::wstring& reportArg, const std::wstring& cfg, const std::wstring& ini,
              const std::wstring& opt, DWORD deadlineS,
              bool noUi, const std::wstring& choice)
{
	Popup p;
	p.cfg = cfg;
	p.ini = ini;
	p.opt = opt;
	std::wstring report = FullPath(reportArg);
	Log log = {IsDir(report) ? report + L"\\helper.log" : std::wstring()};
	p.log = log;
	log(L"started for EXE pid " + Num(pid) + L", report " + report + L", config " + cfg + L", options " + ini +
	    L", deadline " + Num(deadlineS) + L" s");
	// Ticket 0635 (MC #9080): the patch switched off while config.ini was still in the patch's form (stage off-switch,
	// proxy_rt.cpp OffD33NoPlay) is not a failure of the 64-bit part: its own words, and no Remove button (it is off).
	const std::string stage = ReportStage(report);
	const bool offSwitch = stage == kStageOffSwitch;
	// D240 (ticket 0682): after a failure the patch stays on. Two stages keep the switch-off of before D240: off-switch
	// (above) and exe-build (ticket 0588: this EXE build is not supported, so every start would end with no play).
	const bool switchOff = offSwitch || stage == kStageExeBuild;
	const bool notDx11 = stage == kStageNotDx11;  // ticket 0863: nothing restored or set, no Remove button
	if (stage != kStageFallbackDll && !notDx11)  // ticket 0721: that stage says its own line below (0863: this one too)
	log(switchOff ? L"stage " + Widen(stage) + L": the patch is switched off after the EXE's end (no Remove button)"
	              : L"stage " + (stage.empty() ? std::wstring(L"(none named)") : Widen(stage)) +
	                    L": the patch stays on (D240); the popup offers \"" + kRemoveLabel + L"\"");
	const std::wstring offHead = L"The patch is switched off, but the game's settings file (config.ini) was still in the form "
	                             L"the patch uses. The game would have drawn a broken map, so it was ended before the map "
	                             L"appeared.";
	// 1. the EXE's end
	int code = 0;
	bool ended = false;
	HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid);
	if (!h)
	{
		DWORD e = GetLastError();
		if (e == ERROR_INVALID_PARAMETER)
		{
			ended = true;
			log(L"the EXE had already ended (no process " + Num(pid) + L")");
		}
		else
			log(L"cannot wait for process " + Num(pid) + L" (Windows error " + Num(e) + L"): treated as not ended");
	}
	else
	{
		DWORD w = WaitForSingleObject(h, deadlineS * 1000);
		CloseHandle(h);
		ended = w == WAIT_OBJECT_0;
		log(ended ? L"the EXE ended" : L"the EXE did not end within the deadline");
	}
	if (!ended)
	{
		log(L"nothing restored, nothing set: config.ini still holds the patch's settings");
		if (notDx11)
			p.lines.push_back(std::wstring(kNotDx11Head) + L" 游戏在 " + Num(deadlineS) +
			                  L" 秒内没有关闭；请关闭它，然后启动 DirectX 11 版本。");
		else if (switchOff)
			p.lines.push_back((offSwitch ? offHead + L" 但游戏在 "
			                             : L"补丁的 64 位部分失败，且游戏在 ") +
			                  Num(deadlineS) + L" 秒内没有关闭。请关闭游戏，然后运行 \"sp64helper off\"（在补丁 DLL 旁边），"
			                  L"让下次启动进入正常游戏；config.ini 还没有改动。");
		else  // D240: no Remove button while the game may still run (the EXE writes config.ini at its start)
			p.lines.push_back(L"补丁的 64 位部分失败，且游戏在 " + Num(deadlineS) +
			                  L" 秒内没有关闭。补丁保持开启：下次启动仍会使用 64 位补丁。若要移除补丁，"
			                  L"请先关闭游戏，然后运行 \"sp64helper off\"（在补丁 DLL 旁边）；下次启动就是正常游戏。");
		code = 3;
	}
	else if (notDx11)
	{
		// Ticket 0863: the DX9 or Touch EXE of a build the patch supports: the next DirectX 11 start uses the patch.
		log(L"stage exe-not-dx11: the game was started in its DirectX 9 or Touch version; nothing restored, nothing set, "
		    L"no Remove button: the patch stays on for the next start of the DirectX 11 version");
		p.lines.push_back(std::wstring(kNotDx11Head) + L" 游戏在出现地图之前就被结束了。");
	}
	else if (stage == kStageFallbackDll)
	{
		// Ticket 0721: the 32-bit DLL could not be loaded (the proxy ended the game rather than hand the EXE no context).
		// Switching the patch off would not help (the next start needs the same DLL), so: nothing restored or set, no
		// Remove button, and the way out is a new installation.
		log(L"stage fallback-dll: nothing restored, nothing set, no Remove button (the 32-bit DLL is needed with the patch "
		    L"on or off)");
		p.lines.push_back(L"补丁用来替代自身 64 位部分的游戏 32 位 DLL 无法加载，所以游戏在崩溃之前就被结束了。"
		                  L"安装不完整或已损坏（文件缺失，或被杀毒软件移除）：请重新安装补丁。没有做任何修改。");
	}
	else if (!switchOff)
	{
		// D240 (ticket 0682): nothing restored or set; "Remove 64bit patch" is the opt-in off switch, Close keeps it on.
		log(L"nothing restored, nothing set: the patch stays on (config.ini, SP64Options.ini and " + ini +
		    L" as they are); the next start uses the Super Power 64-bit patch again");
		// Ticket 0681: a save made with other mods: its own plain first line, then the same D240 choice
		p.lines.push_back(std::wstring(stage == kStageSaveMods
		                                   ? std::wstring(kSaveModsHead) + L" The game was ended; the next start uses the "
		                                                                   L"64-bit patch again. \""
		                                   : std::wstring(L"The 64-bit part of the patch failed, so the game was ended. The "
		                                                  L"patch stays on: the next start uses the Super Power 64-bit patch again. \"")) +
		                  kRemoveLabel + L"\" switches the patch off and puts your own game settings back, so that the next "
		                  L"start is the normal 32-bit game (sp64helper.exe on switches it on again later). \"Close\" keeps "
		                  L"the patch on.");
		p.remove = true;
	}
	else
	{
		// 2. config.ini back, 3. failed=1
		std::wstring m;
		bool untouched = false;
		if (!DoOffConfig(cfg, &m, &untouched))
		{
			log(L"restore FAILED: " + m + L"; failed= not written");
			p.lines.push_back((offSwitch ? offHead + L" 你的 config.ini 未能恢复（"
			                             : L"补丁的 64 位部分失败，游戏已结束。你的 config.ini 未能恢复（") +
			                  m + L"）。请在下次启动前运行 \"sp64helper off\"（在补丁 DLL 旁边）。");
			code = 4;
		}
		else
		{
			log((untouched ? L"not restored: " : L"restored: ") + m);
			// issue 0030: the switch's second file as off puts it back (a failure here is logged; failed=1 still makes
			// the next start the 32-bit game, for which ServerRenderer means nothing)
			std::wstring om;
			log(DoOffOptions(p.opt, &om) ? om : om + L" (failed=1 is written all the same)");
			std::wstring err;
			if (IniSet(ini, "failed", "1", &err)) log(L"failed=1 written to " + ini);
			else log(L"failed=1 NOT written: " + err);
			if (offSwitch && untouched)
				p.lines.push_back(offHead + L" 你的 config.ini 保持原样：补丁记录的你的设置"
				                  L"（sp64-config-side.ini）缺失或无法读取，所以无法恢复。" +
				                  ConfigByHandText());
			else if (offSwitch)
				p.lines.push_back(offHead + L" 你的 config.ini 已恢复为你自己的设置：重新启动游戏，"
				                  L"它就会以正常游戏运行，补丁处于关闭状态。");
			else if (untouched)  // issue 0378: no usable side file; config.ini was left as it is (stage exe-build)
				p.lines.push_back(std::wstring(kExeBuildHead) + L" 补丁已关闭：下次启动就是正常游戏。"
				                  L"你的 config.ini 保持原样：补丁记录的你的设置"
				                  L"（sp64-config-side.ini）缺失或无法读取，所以没有改动它。安装支持此游戏版本的补丁后，"
				                  L"再运行 sp64helper.exe on（在补丁 DLL 旁边）即可重新开启补丁。");
			else  // stage exe-build
				p.lines.push_back(std::wstring(kExeBuildHead) + L" 你的 config.ini 已恢复为你自己的设置，补丁已关闭："
				                  L"下次启动就是正常游戏。安装支持此游戏版本的补丁后，再运行 sp64helper.exe on"
				                  L"（在补丁 DLL 旁边）即可重新开启补丁。");
			if (offSwitch)
				p.lines.push_back(L"要重新开启补丁，请运行 sp64helper.exe on。以后要关闭补丁，请运行 "
				                  L"sp64helper.exe off，不要手动编辑 sp64proxy.ini；它会帮你恢复 config.ini。");
		}
	}
	ReportLines(p, reportArg, ini);
	if (!p.reportExists && code == 0) code = 1;
	log(L"popup shown");
	Show(p, noUi, choice);
	if (p.remove)
		log(p.removed ? std::wstring(L"popup closed: the patch was removed (") + kRemoveLabel + L")"
		              : std::wstring(L"popup closed: the patch stays on"));
	return code;
}

// ---- report (ticket 0861): the diagnostic report on demand ---------------------------------------------------------
// The error report's folder and its privacy rules (proxy/src/proxy_report.h), made by the player without a failure: a
// wrong picture, a stutter. See the top of this file; research/06-tooling-and-workflows/diagnostic-report.md.
const size_t kRepWholeMax = 256 * 1024;  // a log or text file up to this size is copied whole
const size_t kRepHead = 64 * 1024;       // a larger one: its first kRepHead bytes and its last kRepTail bytes
const size_t kRepTail = 192 * 1024;
const size_t kRepRunFilesMax = 40;       // *.log and *.txt files of the run folder at most
const size_t kRepRunsListed = 10;        // run folder names listed in report.txt, newest first

std::wstring EnvW(const wchar_t* name)
{
	wchar_t buf[1024];
	const DWORD n = GetEnvironmentVariableW(name, buf, 1024);
	return (n > 0 && n < 1024) ? std::wstring(buf, n) : std::wstring();
}

std::string AcpOf(const std::wstring& w)
{
	if (w.empty()) return std::string();
	const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
	std::string a(n > 0 ? n : 0, '\0');
	if (n > 0) WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), &a[0], n, NULL, NULL);
	return a;
}

char LowerA(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }
bool AlnumA(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0x80;
}

// Every case-insensitive occurrence of what (bounded: no letter or digit right before or after it) replaced by with.
std::string ReplaceAllA(const std::string& s, const std::string& what, const std::string& with, bool bounded)
{
	if (what.empty()) return s;
	std::string out;
	out.reserve(s.size());
	size_t i = 0;
	while (i < s.size())
	{
		bool hit = i + what.size() <= s.size();
		for (size_t k = 0; hit && k < what.size(); ++k) hit = LowerA(s[i + k]) == LowerA(what[k]);
		if (hit && (!bounded || ((i == 0 || !AlnumA(s[i - 1])) && (i + what.size() == s.size() || !AlnumA(s[i + what.size()])))))
		{
			out += with;
			i += what.size();
		}
		else
			out += s[i++];
	}
	return out;
}

// The error report's privacy scrub (proxy_report.cpp ProxyReport::Scrub, the same rules in the same order; the helper
// does not link the proxy's sources): 1. the profile folder (UTF-8 and the ANSI code page, either separator, JSON's
// doubled backslashes) becomes %USERPROFILE%; 2. the user and computer names as whole words become <user>, <computer>;
// 3. a SteamID64 (17 digits starting 7656119, not inside a longer number) becomes <steamid>.
std::string ScrubText(const std::string& text)
{
	std::string s = text;
	std::wstring prof = EnvW(L"USERPROFILE");
	while (!prof.empty() && (prof[prof.size() - 1] == L'\\' || prof[prof.size() - 1] == L'/')) prof.erase(prof.size() - 1);
	if (prof.size() > 3)
	{
		const std::string forms[2] = {ToUtf8(prof), AcpOf(prof)};
		for (int f = 0; f < 2; ++f)
		{
			std::string p = forms[f], fwd = p, dbl;
			for (size_t i = 0; i < fwd.size(); ++i)
				if (fwd[i] == '\\') fwd[i] = '/';
			for (size_t i = 0; i < p.size(); ++i) dbl += p[i] == '\\' ? std::string("\\\\") : std::string(1, p[i]);
			s = ReplaceAllA(s, dbl, "%USERPROFILE%", false);
			s = ReplaceAllA(s, p, "%USERPROFILE%", false);
			s = ReplaceAllA(s, fwd, "%USERPROFILE%", false);
		}
	}
	const wchar_t* names[3] = {L"USERNAME", L"COMPUTERNAME", L"USERDOMAIN"};
	const char* subst[3] = {"<user>", "<computer>", "<computer>"};
	for (int k = 0; k < 3; ++k)
	{
		const std::wstring v = EnvW(names[k]);
		if (v.empty()) continue;
		s = ReplaceAllA(s, ToUtf8(v), subst[k], true);
		s = ReplaceAllA(s, AcpOf(v), subst[k], true);
	}
	std::string out;
	size_t i = 0;
	while (i < s.size())
	{
		if (i + 17 <= s.size() && s.compare(i, 7, "7656119") == 0 && (i == 0 || !(s[i - 1] >= '0' && s[i - 1] <= '9')))
		{
			size_t j = i;
			while (j < s.size() && s[j] >= '0' && s[j] <= '9') ++j;
			if (j - i == 17)
			{
				out += "<steamid>";
				i = j;
				continue;
			}
		}
		out += s[i++];
	}
	return out;
}

std::string FmtA(const char* fmt, ...)
{
	char buf[1024];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap);
	va_end(ap);
	return buf;
}

// A file for the report: whole up to kRepWholeMax bytes; else its first kRepHead and its last kRepTail bytes, each cut
// at a line start, with one line between them that says how much was left out (the start of a log holds the build and
// the set-up lines, its end the last frames and the totals). False with *err when it cannot be read.
bool ReadForReport(const std::wstring& path, std::string* out, bool* cut, DWORD* err)
{
	*cut = false;
	out->clear();
	HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
	                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (h == INVALID_HANDLE_VALUE)
	{
		*err = GetLastError();
		return false;
	}
	LARGE_INTEGER sz;
	if (!GetFileSizeEx(h, &sz))
	{
		*err = GetLastError();
		CloseHandle(h);
		return false;
	}
	struct Part
	{
		static bool Read(HANDLE f, LONGLONG at, size_t n, std::string* s, DWORD* e)
		{
			LARGE_INTEGER li;
			li.QuadPart = at;
			s->resize(n);
			DWORD got = 0;
			if (!SetFilePointerEx(f, li, NULL, FILE_BEGIN) || (n && !ReadFile(f, &(*s)[0], (DWORD)n, &got, NULL)))
			{
				*e = GetLastError();
				return false;
			}
			s->resize(got);
			return true;
		}
	};
	bool ok;
	if (sz.QuadPart <= (LONGLONG)kRepWholeMax)
		ok = Part::Read(h, 0, (size_t)sz.QuadPart, out, err);
	else
	{
		std::string head, tail;
		ok = Part::Read(h, 0, kRepHead, &head, err) && Part::Read(h, sz.QuadPart - (LONGLONG)kRepTail, kRepTail, &tail, err);
		if (ok)
		{
			const size_t hn = head.rfind('\n');
			if (hn != std::string::npos) head.erase(hn + 1);
			const size_t tn = tail.find('\n');
			if (tn != std::string::npos) tail.erase(0, tn + 1);
			*out = head + FmtA("[... sp64helper report: %I64u bytes of this file left out here; the first %u KB and the "
			                   "last %u KB are kept ...]\r\n",
			                   (unsigned __int64)(sz.QuadPart - (LONGLONG)head.size() - (LONGLONG)tail.size()),
			                   (unsigned)(kRepHead / 1024), (unsigned)(kRepTail / 1024)) +
			       tail;
			*cut = true;
		}
	}
	CloseHandle(h);
	return ok;
}

bool WriteNewFile(const std::wstring& path, const std::string& bytes, DWORD* err)
{
	HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
	if (h == INVALID_HANDLE_VALUE)
	{
		*err = GetLastError();
		return false;
	}
	DWORD put = 0;
	const BOOL ok = bytes.empty() || WriteFile(h, bytes.data(), (DWORD)bytes.size(), &put, NULL);
	*err = ok ? 0 : GetLastError();
	CloseHandle(h);
	return ok && put == bytes.size();
}

bool MakeDirsW(const std::wstring& dir)
{
	if (dir.empty()) return false;
	if (IsDir(dir)) return true;
	const size_t cut = dir.find_last_of(L"\\/");
	if (cut != std::wstring::npos && cut > 2 && !MakeDirsW(dir.substr(0, cut))) return false;
	return CreateDirectoryW(dir.c_str(), NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool IsFileW(const std::wstring& p)
{
	const DWORD a = GetFileAttributesW(p.c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring DirOfW(const std::wstring& p)
{
	const size_t k = p.find_last_of(L"\\/");
	return k == std::wstring::npos ? std::wstring() : p.substr(0, k);
}

std::wstring BackslashesW(std::wstring p)
{
	for (size_t i = 0; i < p.size(); ++i)
		if (p[i] == L'/') p[i] = L'\\';
	return p;
}

// proxy_rt_logic.cpp ResolvePath: an absolute path as it is, else relative to base (a leading .\ dropped).
std::wstring ResolveW(const std::wstring& base, const std::wstring& p)
{
	if (p.empty()) return p;
	if ((p.size() >= 2 && p[1] == L':') || (p.size() >= 2 && (p[0] == L'\\' || p[0] == L'/') && (p[1] == L'\\' || p[1] == L'/')))
		return BackslashesW(p);
	std::wstring r = BackslashesW(p);
	while (r.size() >= 2 && r[0] == L'.' && r[1] == L'\\') r = r.substr(2);
	return BackslashesW(base) + L"\\" + r;
}

bool IsComponentW(const std::wstring& p, size_t i, const wchar_t* name)
{
	const size_t n = wcslen(name);
	if (i + n > p.size() || _wcsnicmp(p.c_str() + i, name, n) != 0) return false;
	return (i == 0 || p[i - 1] == L'\\' || p[i - 1] == L'/') && (i + n == p.size() || p[i + n] == L'\\' || p[i + n] == L'/');
}

// The player's folder for a file of the patch, by the proxy's rules (proxy_rt_logic.cpp UserLogsDir, proxy_shell.cpp
// OutDirFor, issues 0148 and 2606): an Assets\DLC pair on the path (the modpack form) gives config.ini's folder; else the
// folder before the last MODS folder of the path; else "" (the file is not under MODS: the proxy writes beside itself).
std::wstring UserFolderFor(const std::wstring& path, const std::wstring& cfg)
{
	size_t mods = std::wstring::npos;
	bool dlc = false;
	for (size_t i = 0; i < path.size(); ++i)
	{
		if (i != 0 && path[i - 1] != L'\\' && path[i - 1] != L'/') continue;
		if (IsComponentW(path, i, L"MODS")) mods = i;
		if (IsComponentW(path, i, L"Assets") && IsComponentW(path, i + 7, L"DLC")) dlc = true;
	}
	if (dlc) return BackslashesW(DirOfW(cfg));
	if (mods != std::wstring::npos && mods >= 2) return BackslashesW(path.substr(0, mods - 1));
	return std::wstring();
}

// proxy_rt_logic.cpp IsRunFolderName: <8 digits>-<6 digits>-<digits>-<digits>.
bool IsRunFolderNameW(const std::wstring& s)
{
	struct D
	{
		static bool At(const std::wstring& t, size_t a, size_t n)
		{
			if (a + n > t.size()) return false;
			for (size_t i = a; i < a + n; ++i)
				if (t[i] < L'0' || t[i] > L'9') return false;
			return true;
		}
	};
	if (s.size() < 19 || !D::At(s, 0, 8) || s[8] != L'-' || !D::At(s, 9, 6) || s[15] != L'-') return false;
	size_t i = 16, d = 0;
	while (i < s.size() && s[i] >= L'0' && s[i] <= L'9') ++i, ++d;
	if (!d || i >= s.size() || s[i] != L'-') return false;
	++i;
	d = 0;
	while (i < s.size() && s[i] >= L'0' && s[i] <= L'9') ++i, ++d;
	return d > 0 && i == s.size();
}

// The [system] lines of the error report (proxy_report.cpp SystemText) without the lines of the EXE's own process
// (its address space and memory: the helper runs after the game). advapi32 and ntdll by name (the helper's imports stay
// kernel32, user32, gdi32, shell32).
std::string SystemLines()
{
	std::string s;
	typedef LONG(WINAPI * RtlGetVersionFn)(OSVERSIONINFOEXW*);
	HMODULE nt = GetModuleHandleW(L"ntdll.dll");
	RtlGetVersionFn rgv = nt ? (RtlGetVersionFn)GetProcAddress(nt, "RtlGetVersion") : NULL;
	OSVERSIONINFOEXW vi;
	memset(&vi, 0, sizeof(vi));
	vi.dwOSVersionInfoSize = sizeof(vi);
	if (rgv && rgv(&vi) == 0)
		s += FmtA("windows: %lu.%lu build %lu, service pack %u.%u, product type %u\n", vi.dwMajorVersion, vi.dwMinorVersion,
		          vi.dwBuildNumber, vi.wServicePackMajor, vi.wServicePackMinor, vi.wProductType);
	else
		s += "windows: RtlGetVersion not available\n";
	SYSTEM_INFO si;
	GetNativeSystemInfo(&si);
	s += FmtA("processors: %lu (native architecture %u)\n", si.dwNumberOfProcessors, si.wProcessorArchitecture);
	MEMORYSTATUSEX ms;
	ms.dwLength = sizeof(ms);
	if (GlobalMemoryStatusEx(&ms))
		s += FmtA("memory: physical %I64u MB, available %I64u MB when this report was made\n", ms.ullTotalPhys >> 20,
		          ms.ullAvailPhys >> 20);
	HMODULE adv = LoadLibraryW(L"advapi32.dll");
	typedef LONG(WINAPI * RegOpenFn)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
	typedef LONG(WINAPI * RegQueryFn)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
	typedef LONG(WINAPI * RegCloseFn)(HKEY);
	RegOpenFn regOpen = adv ? (RegOpenFn)GetProcAddress(adv, "RegOpenKeyExA") : NULL;
	RegQueryFn regQuery = adv ? (RegQueryFn)GetProcAddress(adv, "RegQueryValueExA") : NULL;
	RegCloseFn regClose = adv ? (RegCloseFn)GetProcAddress(adv, "RegCloseKey") : NULL;
	for (DWORD i = 0; i < 16; ++i)
	{
		DISPLAY_DEVICEA dd;
		memset(&dd, 0, sizeof(dd));
		dd.cb = sizeof(dd);
		if (!EnumDisplayDevicesA(NULL, i, &dd, 0)) break;
		const bool primary = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
		const bool attached = (dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) != 0;
		if (!attached && !primary) continue;
		std::string drv = "driver version not readable";
		const char* key = strstr(dd.DeviceKey, "\\System\\");
		if (!key) key = strstr(dd.DeviceKey, "\\SYSTEM\\");
		if (key && regOpen && regQuery && regClose)
		{
			HKEY hk;
			if (regOpen(HKEY_LOCAL_MACHINE, key + 1, 0, KEY_READ, &hk) == 0)
			{
				char ver[128] = "", date[128] = "";
				DWORD t = 0, n1 = sizeof(ver) - 1, n2 = sizeof(date) - 1;
				regQuery(hk, "DriverVersion", NULL, &t, (LPBYTE)ver, &n1);
				regQuery(hk, "DriverDate", NULL, &t, (LPBYTE)date, &n2);
				regClose(hk);
				if (ver[0]) drv = FmtA("driver %s (%s)", ver, date[0] ? date : "no date");
			}
		}
		std::string mode = "mode not readable";
		DEVMODEA dm;
		memset(&dm, 0, sizeof(dm));
		dm.dmSize = sizeof(dm);
		if (EnumDisplaySettingsA(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm))
			mode = FmtA("%lux%lu, %lu bpp, %lu Hz", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmBitsPerPel, dm.dmDisplayFrequency);
		s += FmtA("display %lu%s: %s; %s; %s\n", i, primary ? " (primary)" : "", dd.DeviceString, drv.c_str(), mode.c_str());
	}
	s += ProxyHags::Line(regOpen, regQuery, regClose);  // ticket 0869: read only, the same line as SystemText's
	if (adv) FreeLibrary(adv);
	s += VpOverlays::ProgramsLine();  // ticket 0877: RTSS and the known overlay programs running now
	return s;
}

std::wstring CompositeLogPath(const std::wstring& self, const std::wstring& cfg)
{
	const std::wstring user = UserFolderFor(self + L"\\shell_composite.dll", cfg);
	return (user.empty() ? self : user + L"\\Logs") + L"\\shell_composite.log";
}

OverlayCheck CheckOverlays(const std::wstring& compositeLog)
{
	OverlayCheck c;
	std::string err;
	const std::vector<VpOverlays::Found> running = VpOverlays::RunningPrograms(&err);
	c.programs = "正在运行的 overlay 程序: " +
	             (err.empty() ? VpOverlays::Describe(running, "已知的程序都没有运行") : "无法读取（" + err + "）") + "\n";
	// the compositor's lines: the start and the end of the log (the scan's line comes at its load, in the start)
	std::string text;
	bool cut = false;
	DWORD rerr = 0;
	if (ReadForReport(compositeLog, &text, &cut, &rerr))
	{
		size_t at = 0;
		while (c.shellLines.size() < 4 && (at = text.find("LOUD: overlay", at)) != std::string::npos)
		{
			size_t e = text.find_first_of("\r\n", at);
			if (e == std::string::npos) e = text.size();
			const std::string l = text.substr(at, std::min<size_t>(e - at, 400));
			if (std::find(c.shellLines.begin(), c.shellLines.end(), l) == c.shellLines.end()) c.shellLines.push_back(l);
			at = e;
		}
	}
	if (VpOverlays::AnyGrave(running))
		c.warning = L"正在运行 RivaTuner Statistics Server (RTSS)：开着它时，64 位补丁的世界会一直显示为灰色。";
	else if (!c.shellLines.empty())
		c.warning = L"上一局游戏里，RivaTuner Statistics Server (RTSS) 或其他 overlay 挂进了游戏"
		            L"(shell_composite.log)：开着 RTSS 时，64 位补丁的世界会一直显示为灰色。";
	if (!c.warning.empty())
		c.warning += L"请在启动游戏前关闭 RivaTuner Statistics Server（以及会启动它的 MSI Afterburner），"
		             L"或者把 RTSS 对 CivilizationV_DX11.exe 和 server.exe 的 Application detection level 设为 None。";
	return c;
}

// ---- a stored (uncompressed) zip of the report's files: no compression library, no new import (GitHub issues take a
// .zip, not a folder)
unsigned long Crc32(const std::string& d)
{
	static unsigned long table[256];
	static bool made = false;
	if (!made)
	{
		for (unsigned long n = 0; n < 256; ++n)
		{
			unsigned long c = n;
			for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320ul ^ (c >> 1) : c >> 1;
			table[n] = c;
		}
		made = true;
	}
	unsigned long c = 0xFFFFFFFFul;
	for (size_t i = 0; i < d.size(); ++i) c = table[(c ^ (unsigned char)d[i]) & 0xFF] ^ (c >> 8);
	return c ^ 0xFFFFFFFFul;
}

void Put16(std::string& s, unsigned v)
{
	s += (char)(v & 0xFF);
	s += (char)((v >> 8) & 0xFF);
}

void Put32(std::string& s, unsigned long v)
{
	Put16(s, (unsigned)(v & 0xFFFF));
	Put16(s, (unsigned)((v >> 16) & 0xFFFF));
}

struct ZipEntry
{
	std::string name;  // UTF-8 (flag bit 11)
	std::string data;
};

std::string ZipBytes(const std::vector<ZipEntry>& e, const SYSTEMTIME& t)
{
	const unsigned dosTime = (unsigned)((t.wHour << 11) | (t.wMinute << 5) | (t.wSecond / 2));
	const unsigned dosDate = (unsigned)(((t.wYear < 1980 ? 0 : t.wYear - 1980) << 9) | (t.wMonth << 5) | t.wDay);
	std::string z, cd;
	for (size_t i = 0; i < e.size(); ++i)
	{
		const unsigned long crc = Crc32(e[i].data), off = (unsigned long)z.size(), n = (unsigned long)e[i].data.size();
		std::string common;
		Put16(common, 20);       // version needed: 2.0
		Put16(common, 0x0800);   // the name is UTF-8
		Put16(common, 0);        // stored
		Put16(common, dosTime);
		Put16(common, dosDate);
		Put32(common, crc);
		Put32(common, n);
		Put32(common, n);
		Put16(common, (unsigned)e[i].name.size());
		Put16(common, 0);        // no extra field
		Put32(z, 0x04034b50ul);
		z += common + e[i].name + e[i].data;
		Put32(cd, 0x02014b50ul);
		Put16(cd, 20);           // made by: MS-DOS, 2.0
		cd += common;
		Put16(cd, 0);            // no comment
		Put16(cd, 0);            // disk 0
		Put16(cd, 0);            // internal attributes
		Put32(cd, 0);            // external attributes
		Put32(cd, off);
		cd += e[i].name;
	}
	const unsigned long cdOff = (unsigned long)z.size();
	z += cd;
	Put32(z, 0x06054b50ul);
	Put16(z, 0);
	Put16(z, 0);
	Put16(z, (unsigned)e.size());
	Put16(z, (unsigned)e.size());
	Put32(z, (unsigned long)cd.size());
	Put32(z, cdOff);
	Put16(z, 0);
	return z;
}

std::string CrlfA(const std::string& s)
{
	std::string o;
	o.reserve(s.size() + s.size() / 32);
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '\n' && (i == 0 || s[i - 1] != '\r')) o += '\r';
		o += s[i];
	}
	return o;
}

// The report verb. cfg: config.ini (its folder holds GraphicsSettingsDX11.ini, SP64\reports, and in the modpack form
// the Logs folder); ini: sp64proxy.ini (x64_dir=, run_root=, log=, handin=); opt: SP64Options.ini. noUi: print the lines
// only (the tests; COMMON rule 14); box: a message box at the end (started without a console: a double-click).
int CmdReport(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt, bool noUi, bool box)
{
	SYSTEMTIME t;
	GetLocalTime(&t);
	const std::wstring cfgDir = DirOfW(cfg);
	std::wstring root = cfgDir + L"\\SP64\\reports";
	// 2026-12-11: always the patch's own folder; the old deployment's VP64\reports used to win on a machine that has
	// it, so the folder the player was told to send in was the wrong one.
	if (cfgDir.empty() || !MakeDirsW(root))
	{
		Out(L"report: FAILED: the reports folder " + root + L" cannot be created (Windows error " + Num(GetLastError()) +
		    L"); no report");
		return 1;
	}
	wchar_t stamp[64];
	_snwprintf_s(stamp, 64, _TRUNCATE, L"%04u%02u%02u-%02u%02u%02u-diagnostic", t.wYear, t.wMonth, t.wDay, t.wHour,
	             t.wMinute, t.wSecond);
	std::wstring dir;
	for (int n = 1; n < 100 && dir.empty(); ++n)
	{
		std::wstring d = root + L"\\" + stamp + (n > 1 ? L"-" + Num((unsigned long)n) : std::wstring());
		if (CreateDirectoryW(d.c_str(), NULL)) dir = d;
		else if (GetLastError() != ERROR_ALREADY_EXISTS) break;
	}
	if (dir.empty())
	{
		Out(L"report: FAILED: no report folder can be made under " + root + L" (Windows error " + Num(GetLastError()) + L")");
		return 1;
	}

	// where the patch's files are, by the proxy's rules (sp64proxy.ini beside the helper and the proxy)
	const std::wstring self = ExeDir();
	std::string v;
	std::wstring x64Dir = ResolveW(self, IniGet(ini, "x64_dir", &v) && !v.empty() ? Widen(v) : std::wstring(L"SP64"));
	// 目录名迁移期：配置名不存在时，依次探测 SP64、VP64（旧部署）。
	if (!IsDir(x64Dir))
	{
		static const wchar_t* const kFallbacks[] = {L"SP64", L"VP64"};
		for (size_t i = 0; i < sizeof(kFallbacks) / sizeof(kFallbacks[0]); ++i)
		{
			const std::wstring cand = ResolveW(self, kFallbacks[i]);
			if (IsDir(cand)) { x64Dir = cand; break; }
		}
	}
	const std::wstring user = UserFolderFor(self + L"\\sp64proxy.log", cfg);
	std::wstring runRoot;
	std::wstring runRule;
	if (IniGet(ini, "run_root", &v) && !v.empty())
	{
		runRoot = ResolveW(self, Widen(v));
		runRule = L"run_root= of sp64proxy.ini";
	}
	else
	{
		const std::wstring logsUser = UserFolderFor(x64Dir + L"\\run", cfg);
		runRoot = logsUser.empty() ? x64Dir + L"\\run" : logsUser + L"\\Logs\\SP64\\run";
		runRule = logsUser.empty() ? L"beside the patch, which is not under MODS" : L"the player's Logs folder, issue 0148";
	}
	const std::wstring compositeUser = UserFolderFor(self + L"\\shell_composite.dll", cfg);
	const std::wstring compositeLog = (compositeUser.empty() ? self : compositeUser + L"\\Logs") + L"\\shell_composite.log";

	std::vector<ZipEntry> files;
	std::vector<std::string> attached, notAttached;
	// one file into the folder and the zip; a name already taken gets a number in front (as the error report)
	struct Adder
	{
		std::wstring dir;
		std::vector<ZipEntry>* files;
		std::vector<std::string>* attached;
		std::vector<std::string>* notAttached;
		void Add(const std::wstring& src, std::wstring name, const char* what)
		{
			std::string text;
			bool cut = false;
			DWORD err = 0;
			if (!ReadForReport(src, &text, &cut, &err))
			{
				notAttached->push_back(ScrubText(FmtA("%s: %s cannot be read (Windows error %lu)", what, ToUtf8(src).c_str(),
				                                      err)));
				return;
			}
			const std::wstring base = name;
			for (int n = 1; GetFileAttributesW((dir + L"\\" + name).c_str()) != INVALID_FILE_ATTRIBUTES && n < 100; ++n)
				name = Num((unsigned long)n) + L"-" + base;
			const std::string bytes = ScrubText(text);
			DWORD werr = 0;
			if (!WriteNewFile(dir + L"\\" + name, bytes, &werr))
			{
				notAttached->push_back(FmtA("%s: %s could not be written (Windows error %lu)", what, ToUtf8(name).c_str(), werr));
				return;
			}
			ZipEntry z;
			z.name = ToUtf8(name);
			z.data = bytes;
			files->push_back(z);
			attached->push_back(ScrubText(FmtA("%s: %s, %s %s", ToUtf8(name).c_str(), what,
			                                   cut ? "the start and the end of" : "a copy of", ToUtf8(src).c_str())));
		}
	} add = {dir, &files, &attached, &notAttached};

	add.Add(ini, L"sp64proxy.ini", "the proxy's settings");
	add.Add(opt, L"SP64Options.ini", "the patch's options");
	add.Add(cfgDir + L"\\GraphicsSettingsDX11.ini", L"GraphicsSettingsDX11.ini", "the game's graphics settings");
	add.Add(x64Dir + L"\\manifest.json", L"manifest.json", "the pack's manifest");
	add.Add(compositeLog, L"shell_composite.log", "the compositor's log of the last game");
	// ticket 0385: a process whose rename of the older log was refused wrote shell_composite.<pid>.log instead; the
	// earlier processes' logs are kept as shell_composite.<stamp>.log. The newest of them by write time is attached too
	// when it is newer than shell_composite.log (that game is then the last one).
	{
		const std::wstring cdir = DirOfW(compositeLog);
		WIN32_FILE_ATTRIBUTE_DATA main;
		FILETIME mainT = {0, 0};
		if (GetFileAttributesExW(compositeLog.c_str(), GetFileExInfoStandard, &main)) mainT = main.ftLastWriteTime;
		WIN32_FIND_DATAW fd;
		std::wstring newest;
		FILETIME newestT = mainT;
		HANDLE h = FindFirstFileW((cdir + L"\\shell_composite.*.log").c_str(), &fd);
		if (h != INVALID_HANDLE_VALUE)
		{
			do
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && CompareFileTime(&fd.ftLastWriteTime, &newestT) > 0)
				{
					newest = fd.cFileName;
					newestT = fd.ftLastWriteTime;
				}
			while (FindNextFileW(h, &fd));
			FindClose(h);
		}
		if (!newest.empty())
			add.Add(cdir + L"\\" + newest, newest, "the compositor's newest log (newer than shell_composite.log)");
	}

	// the run folders: the newest (the proxy's names start with the time, so the last by name) is attached
	std::vector<std::wstring> runs;
	{
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW((runRoot + L"\\*").c_str(), &fd);
		if (h != INVALID_HANDLE_VALUE)
		{
			do
				if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
				    IsRunFolderNameW(fd.cFileName))
					runs.push_back(fd.cFileName);
			while (FindNextFileW(h, &fd));
			FindClose(h);
		}
	}
	std::sort(runs.begin(), runs.end());
	std::wstring runDir;
	std::wstring proxyBuild;
	std::vector<std::string> dumps;
	size_t runFiles = 0, runSkipped = 0;
	if (!runs.empty())
	{
		runDir = runRoot + L"\\" + runs.back();
		std::vector<std::wstring> names;
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW((runDir + L"\\*").c_str(), &fd);
		if (h != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
				const std::wstring nm = fd.cFileName;
				const size_t dot = nm.find_last_of(L'.');
				const std::wstring ext = dot == std::wstring::npos ? std::wstring() : nm.substr(dot);
				if (_wcsicmp(ext.c_str(), L".log") == 0 || _wcsicmp(ext.c_str(), L".txt") == 0) names.push_back(nm);
				else if (_wcsicmp(ext.c_str(), L".dmp") == 0)
					dumps.push_back(ScrubText(FmtA("%s\\%s: %I64u bytes", ToUtf8(runDir).c_str(), ToUtf8(nm).c_str(),
					                               ((unsigned __int64)fd.nFileSizeHigh << 32) | fd.nFileSizeLow)));
			} while (FindNextFileW(h, &fd));
			FindClose(h);
		}
		std::sort(names.begin(), names.end());
		for (size_t i = 0; i < names.size(); ++i)
		{
			if (runFiles >= kRepRunFilesMax)
			{
				++runSkipped;
				continue;
			}
			add.Add(runDir + L"\\" + names[i], names[i], "the newest run folder's file");
			++runFiles;
		}
		proxyBuild = FirstLine(runDir + L"\\sp64proxy.log");
	}
	// the proxy's log of a boot without a run folder (mode=off): <user>\Logs\SP64\sp64proxy.log (issue 0148), and log=;
	// 旧部署的日志在 <user>\Logs\VP64\：新目录没有时读旧目录。
	const std::wstring logNew = user.empty() ? std::wstring() : user + L"\\Logs\\SP64\\sp64proxy.log";
	const std::wstring logOld = user.empty() ? std::wstring() : user + L"\\Logs\\VP64\\sp64proxy.log";
	const std::wstring logPath = !logNew.empty() && IsFileW(logNew) ? logNew : (IsFileW(logOld) ? logOld : std::wstring());
	if (!logPath.empty())
		add.Add(logPath, L"vpproxy-outside-run.log", "the proxy's log of a boot without a run folder");
	if (IniGet(ini, "log", &v) && !v.empty())
		add.Add(ResolveW(self, Widen(v)), L"vpproxy-log-key.log", "the proxy's log named by log= of sp64proxy.ini");

	// report.txt
	std::string r;
	r += "Super Power 64 位补丁 诊断报告（由 sp64helper report 按需生成，ticket 0861）\n";
	r += FmtA("written %04u-%02u-%02u %02u:%02u:%02u (local time)\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
	          t.wSecond);
	r += "folder: " + ToUtf8(dir) + "\n";
	r += "\n本报告是按需生成的，不是故障之后自动生成的：用于地图显示异常、卡顿或任何其他需要检查的问题。\n"
	     "它包含的文件类型与补丁的错误报告相同。请在 issue 中说明你看到了什么、发生的时间\r\n"
	     "（回合数、当时屏幕上的内容），并附上本文件夹旁同名的 .zip 文件。\n";
	r += "\n[patch]\n";
	r += "helper: " + ToUtf8(self) + "\\sp64helper.exe\n";
	r += "proxy (the newest run's sp64proxy.log, first line): " +
	     (proxyBuild.empty() ? std::string("(no run folder or no sp64proxy.log in it)") : ToUtf8(proxyBuild)) + "\n";
	r += "x64 folder: " + ToUtf8(x64Dir) + "\n";
	r += "\n[switch] (as sp64helper status reads it)\n";
	std::wstring grey;  // ticket 0872: the grey-world warning, also said to the player first
	{
		const char* names[] = {"off", "on", "partial", "nofile"};
		cfgini::Result d;
		const cfgini::State cst = cfgini::Status(cfg, &d);
		r += std::string("config.ini: ") + names[(int)cst] + " (" + ToUtf8(cfg) + ")\n";
		if (!d.keys.empty()) r += "config.ini keys that differ: " + ToUtf8(Join(d.keys)) + "\n";
		std::string otext;
		bool odec = false;
		const int ov = ReadSmallFile(opt, &otext, false) ? cfgini::RendererValue(otext, &odec) : 0;
		cfgini::Result od;
		const cfgini::State ost = cfgini::RendererStatus(opt, &od);
		r += std::string("SP64Options.ini: ") + names[(int)ost] + ", ServerRenderer = " + FmtA("%d", ov) +
		     (odec ? "" : " (default)") + "\n";
		std::string mode, failed;
		r += "sp64proxy.ini mode: " + (IniGet(ini, "mode", &mode) ? mode : std::string("(not set)")) + "\n";
		r += "sp64proxy.ini failed: " + (IniGet(ini, "failed", &failed) ? failed : std::string("(not set)")) + "\n";
		// ticket 0872: the DLL the game would load (K15's grey world)
		const GameDll g = CheckGameDll(self, cfg, cst == cfgini::State::On || cst == cfgini::State::Partial);
		r += "\n[game DLL] (ticket 0872: is the game's DLL the patch's?)\n";
		for (size_t i = 0; i < g.lines.size(); ++i) r += ToUtf8(g.lines[i]) + "\n";
		// The EXE writes config.ini early in its front end at every start, and nowhere else (release-driver.md W3c.2), and
		// the proxy's run folders are named by their local start time: the two times side by side tell a reader whether the
		// last start of the game made a run folder. No verdict: in the modpack form the proxy may boot before the EXE's
		// write (not measured), so the order alone proves nothing.
		WIN32_FILE_ATTRIBUTE_DATA ca;
		FILETIME lt;
		SYSTEMTIME cs;
		if (GetFileAttributesExW(cfg.c_str(), GetFileExInfoStandard, &ca) && FileTimeToLocalFileTime(&ca.ftLastWriteTime, &lt) &&
		    FileTimeToSystemTime(&lt, &cs))
			r += FmtA("config.ini last written: %04u-%02u-%02u %02u:%02u:%02u (local time; the game writes it early at each "
			          "start)\n", cs.wYear, cs.wMonth, cs.wDay, cs.wHour, cs.wMinute, cs.wSecond);
		r += "newest run folder of the patch: " +
		     (runs.empty() ? std::string("none (the 64-bit part never booted from this run root)") : ToUtf8(runs.back())) + "\n";
		if (!g.warning.empty())
		{
			r += "WARNING: " + ToUtf8(g.warning) + "\n";
			grey = g.warning;
		}
	}
	r += "\n[runs]\n";
	r += "run root: " + ToUtf8(runRoot) + " (" + ToUtf8(runRule) + ")\n";
	if (runs.empty()) r += "(no run folder found: the game has not run with the patch's 64-bit part yet, or run_root= points elsewhere)\n";
	else
	{
		r += "attached: " + ToUtf8(runs.back()) + FmtA(" (%u file(s)", (unsigned)runFiles) +
		     (runSkipped ? FmtA(", %u more left out", (unsigned)runSkipped) : std::string()) + ")\n";
		r += "run folders (newest first; the name is the start time and the game's process id):\n";
		for (size_t i = 0; i < runs.size() && i < kRepRunsListed; ++i) r += "  " + ToUtf8(runs[runs.size() - 1 - i]) + "\n";
		if (runs.size() > kRepRunsListed) r += FmtA("  (%u older)\n", (unsigned)(runs.size() - kRepRunsListed));
	}
	r += "shell_composite.log: " + ToUtf8(compositeLog) + "\n";
	r += "\n[system]\n" + SystemLines();
	// ticket 0877: the compositor's overlay lines of the last game, and the warning (RTSS: fork issue #14's grey world)
	const OverlayCheck oc = CheckOverlays(compositeLog);
	r += "overlay lines of the last game (shell_composite.log): " +
	     std::string(oc.shellLines.empty() ? "none\n" : FmtA("%u\n", (unsigned)oc.shellLines.size()));
	for (size_t i = 0; i < oc.shellLines.size(); ++i) r += "  " + ScrubText(oc.shellLines[i]) + "\n";
	if (!oc.warning.empty()) r += "WARNING: " + ToUtf8(oc.warning) + "\n";
	r += "\n[attachments] (in this folder and in the zip)\n";
	for (size_t i = 0; i < attached.size(); ++i) r += attached[i] + "\n";
	if (attached.empty()) r += "(none)\n";
	r += "\n[not attached]\n";
	for (size_t i = 0; i < notAttached.size(); ++i) r += notAttached[i] + "\n";
	if (notAttached.empty()) r += "(none)\n";
	r += "\n[server minidump] (not in this folder)\n";
	if (dumps.empty()) r += "(none in the newest run folder)\n";
	else
	{
		for (size_t i = 0; i < dumps.size(); ++i) r += dumps[i] + "\n";
		r += "It is NOT in this folder: it holds your game state and may hold paths with your Windows user name, and\n"
		     "reports are public. Do not attach it to a public issue; the developers may ask for it.\n";
	}
	r += "\n[left out]\n"
	     "Your Steam id, computer name and Windows user name (every path is written relative to %USERPROFILE%), your\n"
	     "saves, config.ini (its patch keys are summed up under [switch]), any dump of a process, and the run folder's\n"
	     "databases.\n";
	const std::string rep = CrlfA(ScrubText(r));
	DWORD err = 0;
	if (!WriteNewFile(dir + L"\\report.txt", rep, &err))
	{
		Out(L"report: FAILED: " + dir + L"\\report.txt could not be written (Windows error " + Num(err) + L")");
		return 1;
	}
	ZipEntry rz;
	rz.name = "report.txt";
	rz.data = rep;
	files.insert(files.begin(), rz);
	const std::wstring zip = dir + L".zip";
	const std::string zbytes = ZipBytes(files, t);
	const bool zipped = WriteNewFile(zip, zbytes, &err);

	std::vector<std::wstring> say;
	if (!grey.empty()) say.push_back(L"WARNING: " + grey);   // ticket 0872: first, it may be the whole answer
	if (!oc.warning.empty()) say.push_back(L"WARNING: " + oc.warning);   // ticket 0877: likewise (RTSS)
	if (g_lang == 0)
		say.push_back(L"诊断报告已写入 " + dir + L"（report.txt 和 " + Num((unsigned long)attached.size()) + L" 个文件）。");
	else
		say.push_back(L"A diagnostic report was written to " + dir + L" (report.txt and " + Num((unsigned long)attached.size()) +
		              L" file(s)).");
	if (zipped)
	{
		if (g_lang == 0)
			say.push_back(L"同样内容已打包成一个 zip 文件，可直接上传：" + zip + L"（" + Num((unsigned long)zbytes.size()) + L" 字节）。");
		else
			say.push_back(L"The same files are in one zip file, ready to attach: " + zip + L" (" +
			              Num((unsigned long)zbytes.size()) + L" bytes).");
	}
	else
	{
		if (g_lang == 0)
			say.push_back(L"zip 文件 " + zip + L" 未能写入（Windows 错误 " + Num(err) + L"）；请直接上传文件夹里的文件。");
		else
			say.push_back(L"The zip file " + zip + L" could not be written (Windows error " + Num(err) +
			              L"); attach the folder's files instead.");
	}
	std::string h;
	say.push_back(IniGet(ini, "handin", &h) && !h.empty() ? Widen(h) : std::wstring(kDefaultHandin[g_lang]));
	say.push_back(kPublic[g_lang]);
	for (size_t i = 0; i < say.size(); ++i) Out(L"report: " + say[i]);
	if (noUi) Out(zipped ? L"open: explorer /select," + zip : L"open: explorer " + dir);
	else
	{
		if (zipped) ShellExecuteW(NULL, L"open", L"explorer.exe", (L"/select,\"" + zip + L"\"").c_str(), NULL, SW_SHOWNORMAL);
		else ShellExecuteW(NULL, L"explore", dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
		if (box)
		{
			std::wstring text;
			for (size_t i = 0; i < say.size(); ++i) text += (i ? L"\r\n\r\n" : L"") + say[i];
			MessageBoxW(NULL, text.c_str(), L"Super Power 64 位补丁：诊断报告",
			            MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
		}
	}
	return zipped ? 0 : 1;
}

int Usage()
{
	Out(L"用法: sp64helper on|off|status [--config <config.ini>] [--options <sp64proxy.ini>] [--vp64-options <SP64Options.ini>]");
	Out(L"用法: sp64helper failed --pid <EXE pid> --report <dir> [--options <sp64proxy.ini>] [--config <config.ini>] "
	    L"[--vp64-options <SP64Options.ini>] "
	    L"[--deadline-s N] [--no-ui] [--no-ui-choice open|remove|close]");
	Out(L"用法: sp64helper popup --report <dir> [--options <sp64proxy.ini>] [--no-ui] [--no-ui-choice open|close]");
	Out(L"用法: sp64helper visual-additions on|off|status [--vp64-options <SP64Options.ini>] [--config <config.ini>]");
	Out(L"用法: sp64helper report [--config <config.ini>] [--options <sp64proxy.ini>] [--vp64-options <SP64Options.ini>] [--no-ui]");
	Out(L"用法: sp64helper settings [--config <config.ini>] [--vp64-options <SP64Options.ini>] [--no-ui]");
	return 2;
}

bool ParseUlong(const std::wstring& s, unsigned long* v)
{
	if (s.empty() || s.size() > 9) return false;
	unsigned long n = 0;
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] < L'0' || s[i] > L'9') return false;
		n = n * 10 + (s[i] - L'0');
	}
	*v = n;
	return true;
}
// ---- the double-click window: language choice, the log button and the status/switch button ------------------------
// The fourth button (2026-12-11): advanced settings. Its label sits here because GuiApplyText, which comes before the
// window below, names it; the dialog itself is after GuiSwitch.
static const wchar_t* const kGuiAdvancedLabel[2] = {L"高级设置…", L"Advanced settings…"};
struct MainGuiState
{
    int lang;  // 0 简体中文, 1 English
    HWND hwnd, combo, label, status, logStatus, btnLog, btnLogToggle, btnSwitch, btnAdvanced;
    std::wstring cfg, ini, opt;
};

static const wchar_t* const kGuiWindowTitle[2] = {L"Super Power 64 位补丁", L"Super Power 64-bit patch"};
static const wchar_t* const kGuiLangLabel[2] = {L"语言：", L"Language:"};
static const wchar_t* const kGuiLogLabel[2] = {L"生成日志（诊断报告）", L"Generate log (diagnostic report)"};
static const wchar_t* const kGuiSwitchLabel[2] = {L"检测状态 / 开或关补丁", L"Check status / switch on or off"};
static const wchar_t* const kGuiLogStateLow[2] = {L"日志：低量诊断（默认）", L"Logging: low (default)"};
static const wchar_t* const kGuiLogStateFull[2] = {L"日志：完整调试（写入量大）", L"Logging: full (large files)"};
static const wchar_t* const kGuiLogStateOff[2] = {L"日志：已关闭", L"Logging: off"};
static const wchar_t* const kGuiLogToggle[2] = {L"切换日志档位", L"Cycle log level"};
static const wchar_t* const kGuiLogStateForced[2] = {L"日志：完整（config.ini 强制）", L"Logging: full (forced by config.ini)"};
static const wchar_t* const kGuiLogConfigForced[2] = {L"config.ini 的 LoggingEnabled=1 会强制开启日志，请先在 config.ini 里改成 0。", L"config.ini has LoggingEnabled=1, which forces logging on; set it to 0 first."};
static const wchar_t* const kGuiLogWriteFailed[2] = {L"无法写入", L"Cannot write"};
static const wchar_t* const kGuiBusy[2] = {L"正在处理…", L"Working…"};
static const wchar_t* const kGuiLogDone[2] = {L"日志已生成。", L"Log generated."};
static const wchar_t* const kGuiOn[2] = {L"当前状态：已开启", L"Status: on"};
static const wchar_t* const kGuiOff[2] = {L"当前状态：已关闭", L"Status: off"};
static const wchar_t* const kGuiPartial[2] = {L"当前状态：部分开启", L"Status: partial"};
static const wchar_t* const kGuiNoFile[2] = {L"当前状态：未安装", L"Status: not installed"};

static std::wstring GuiStatusText(const MainGuiState& g)
{
    cfgini::Result d, od;
    const cfgini::State cst = cfgini::Status(g.cfg, &d);
    const cfgini::State ost = cfgini::RendererStatus(g.opt, &od);
    const cfgini::State st = cst == cfgini::State::NoFile ? cst : (cst == ost ? cst : cfgini::State::Partial);
    switch (st)
    {
    case cfgini::State::On: return kGuiOn[g.lang];
    case cfgini::State::Off: return kGuiOff[g.lang];
    case cfgini::State::Partial: return kGuiPartial[g.lang];
    default: return kGuiNoFile[g.lang];
    }
}

static void GuiApplyText(MainGuiState& g);

// 0 off, 1 low, 2 full: same precedence as the proxy (dll_log_level, else legacy dll_logs, then LoggingEnabled=1 = full).
static int GuiLogLevel(const MainGuiState& g, bool* fromConfig)
{
    std::string v;
    bool levelSet = false;
    int level = 0;
    if (IniGet(g.ini, "dll_log_level", &v))
    {
        if (v == "off") { level = 0; levelSet = true; }
        else if (v == "low") { level = 1; levelSet = true; }
        else if (v == "full") { level = 2; levelSet = true; }
    }
    if (!levelSet) level = IniGet(g.ini, "dll_logs", &v) && v == "1" ? 2 : 0;
    bool cfg = false;
    if (IniGet(g.cfg, "LoggingEnabled", &v) && v == "1") cfg = true;
    if (fromConfig) *fromConfig = cfg;
    return cfg ? 2 : level;
}

static std::wstring GuiLogText(const MainGuiState& g)
{
    bool forced = false;
    const int level = GuiLogLevel(g, &forced);
    if (forced) return kGuiLogStateForced[g.lang];
    if (level == 2) return kGuiLogStateFull[g.lang];
    if (level == 1) return kGuiLogStateLow[g.lang];
    return kGuiLogStateOff[g.lang];
}

static void GuiToggleLog(MainGuiState& g)
{
    bool fromConfig = false;
    const int level = GuiLogLevel(g, &fromConfig);
    if (fromConfig)
    {
        MessageBoxW(g.hwnd, kGuiLogConfigForced[g.lang], kGuiWindowTitle[g.lang], MB_OK | MB_ICONINFORMATION);
        return;
    }
    const int next = level == 0 ? 1 : (level == 1 ? 2 : 0);
    std::wstring err;
    if (!IniSet(g.ini, "dll_log_level", next == 0 ? "off" : (next == 1 ? "low" : "full"), &err))
    {
        MessageBoxW(g.hwnd, (std::wstring(kGuiLogWriteFailed[g.lang]) + L" " + g.ini + L": " + err).c_str(),
                    kGuiWindowTitle[g.lang], MB_OK | MB_ICONWARNING);
        return;
    }
    GuiApplyText(g);
}

static void GuiApplyText(MainGuiState& g)
{
    SetWindowTextW(g.hwnd, kGuiWindowTitle[g.lang]);
    SetWindowTextW(g.label, kGuiLangLabel[g.lang]);
    SetWindowTextW(g.btnLog, kGuiLogLabel[g.lang]);
    SetWindowTextW(g.btnSwitch, kGuiSwitchLabel[g.lang]);
    SetWindowTextW(g.btnAdvanced, kGuiAdvancedLabel[g.lang]);
    SetWindowTextW(g.status, GuiStatusText(g).c_str());
    SetWindowTextW(g.logStatus, GuiLogText(g).c_str());
    SetWindowTextW(g.btnLogToggle, kGuiLogToggle[g.lang]);
    bool forced = false;
    GuiLogLevel(g, &forced);
    EnableWindow(g.btnLogToggle, forced ? FALSE : TRUE);
}

static void GuiGenerateLog(MainGuiState& g)
{
    SetWindowTextW(g.status, kGuiBusy[g.lang]);
    SetWindowTextW(g.btnLog, kGuiBusy[g.lang]);
    CmdReport(g.cfg, g.ini, g.opt, false, true);
    SetWindowTextW(g.btnLog, kGuiLogLabel[g.lang]);
    SetWindowTextW(g.status, kGuiLogDone[g.lang]);
}

static void GuiSwitch(MainGuiState& g)
{
    cfgini::Result d;
    const cfgini::State cst = cfgini::Status(g.cfg, &d);
    const bool on = cst == cfgini::State::On || cst == cfgini::State::Partial;
    SetWindowTextW(g.status, kGuiBusy[g.lang]);
    SetWindowTextW(g.btnSwitch, kGuiBusy[g.lang]);
    if (on) CmdOff(g.cfg, g.ini, g.opt);
    else CmdOn(g.cfg, g.ini, g.opt);
    SetWindowTextW(g.btnSwitch, kGuiSwitchLabel[g.lang]);
    SetWindowTextW(g.status, GuiStatusText(g).c_str());
}

// ---- advanced settings (2026-12-11) --------------------------------------------------------------------------------
// Only the switches a bug report asks a player to change: everything else is one "more settings" click away, because the
// 43 keys of SP64Options.ini include visual features that must not be flipped at random, and a wall of switches is a
// support burden. Ranges and defaults are copied from options/src/sp64_options.cpp (the helper does not link that loader;
// keep them in step, as the [Extras] EnableVisualAdditions copy is kept). One row writes config.ini instead:
// [CIV5MPDLL] CrashMiniDumps, the crash dump's size (0 none, 1 modules and thread stacks, 2 the whole process memory,
// which reached 8 GB in run 20261210-110708).
static const wchar_t* const kGuiAdvTitle[2] = {L"高级设置（调试用）", L"Advanced settings (for diagnosis)"};
static const wchar_t* const kGuiAdvIntro[2] = {
    L"这里只列出排查问题时需要你改动的开关。改动在下次启动游戏后生效；其它参数请点下面的“更多设置”。",
    L"Only the switches a bug report asks you to change are listed. They take effect at the next start of the game; for "
    L"the other parameters press \"More settings\"."};
static const wchar_t* const kGuiAdvSave[2] = {L"保存并关闭", L"Save and close"};
static const wchar_t* const kGuiAdvCancel[2] = {L"取消", L"Cancel"};
static const wchar_t* const kGuiAdvMore[2] = {L"更多设置（打开参数文件）…", L"More settings (open the file)…"};
static const wchar_t* const kGuiAdvRestart[2] = {L"改动在下次启动游戏后生效。", L"Changes take effect at the next start of the game."};
static const wchar_t* const kGuiAdvSaved[2] = {L"已写入 %u 项设置。", L"%u setting(s) written."};
static const wchar_t* const kGuiAdvNothing[2] = {L"没有改动。", L"Nothing was changed."};
static const wchar_t* const kGuiAdvNotWritten[2] = {L"\r\n\r\n没有写入的项：", L"\r\n\r\nNot written:"};
static const wchar_t* const kGuiAdvNoFile[2] = {
    L"还没有 SP64Options.ini：先启动一次游戏，让补丁生成它，再回来改。",
    L"There is no SP64Options.ini yet: start the game once so the patch writes it, then come back."};

// The option texts are written for players, not for programmers: what happens, and when to change it. A row with labels
// is a drop-down (关/开 and the like); a row without is a number box.
static const wchar_t* const kLblOnOffZh[2] = {L"关", L"开"};
static const wchar_t* const kLblOnOffEn[2] = {L"Off", L"On"};
static const wchar_t* const kLblLeaderZh[3] = {L"不显示", L"需要时显示", L"全部加载"};
static const wchar_t* const kLblLeaderEn[3] = {L"Not shown", L"When needed", L"All loaded"};
static const wchar_t* const kLblDumpZh[3] = {L"不生成", L"只生成小文件（推荐）", L"生成完整内存（很大）"};
static const wchar_t* const kLblDumpEn[3] = {L"None", L"Small file only (recommended)", L"Whole memory (very large)"};

struct AdvRow
{
    const char* section;      // SP64Options.ini section; unused when cfgIni
    const char* key;
    int minV, maxV, defV;
    bool cfgIni;              // config.ini's [CIV5MPDLL] instead of SP64Options.ini
    const wchar_t* title[2];  // 0 简体中文, 1 English
    const wchar_t* desc[2];   // one line, said in the row
    const wchar_t* const* labels[2];  // the value's names, minV..maxV; NULL: a number box
};

static const AdvRow kAdvRows[] = {
    {"Renderer", "ServerRenderer", 0, 1, 0, false, {L"由补丁绘制画面（总开关）", L"The patch draws the map (master)"},
     {L"关掉后地图由游戏自己画；画面出错、卡住时先关它", L"Off: the game draws its own map. Try this first on a picture fault"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Renderer", "ServerUnits", 0, 1, 0, false, {L"由补丁绘制单位", L"The patch draws the units"},
     {L"单位位置不对、闪烁或消失时关掉（需总开关也开）", L"On: units and cities come from the patch (needs the master on); off if they are misplaced or flicker"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Renderer", "WhiteFogMask", 0, 1, 1, false, {L"模型贴图正常（白雾遮罩）", L"Models keep their textures (white fog mask)"},
     {L"关掉后建筑、资源、树会变暗红色（雾效果关闭时）", L"On: buildings, wonders, resources and trees keep their colours; off: dark red once the game's fog drawing is off"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Renderer", "HideTreadEffect", 0, 1, 1, false, {L"隐藏坦克履带滚动", L"Hide the tank tread effect"},
     {L"关掉会还原履带滚动，但履带可能和坦克对不上", L"On: no scrolling treads (the hull is unchanged); off: as the game draws them, they can lag behind the tank"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Renderer", "ModelStore", 0, 1, 1, false, {L"缓存模型（少闪一下）", L"Keep models cached (less flashing)"},
     {L"关掉后城市和改良设施可能闪一下（省内存）", L"On: cities and improvements stop flashing away for a frame, at some tens of MB; off: they may vanish for a moment"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Performance", "AiUpdateTickMs", -1, 100, 0, false, {L"电脑回合的节奏（毫秒）", L"AI turn pacing (ms)"},
     {L"0 最快（默认）；数字越大越慢越平滑；-1 同原版", L"0 = the fastest AI turns (default); larger is slower but smoother; -1 = as stock"},
     {NULL, NULL}},
    {"Performance", "RenderFrameJobs", -1, 8, -1, false, {L"画面准备用几个线程", L"Threads that prepare the picture"},
     {L"-1 自动（默认）；卡顿、闪黑、花屏时填 0，更稳稍慢", L"-1 = automatic (default); fill in 0 on stutter, flashing or garbled tiles: one thread only, steadier and a little slower"},
     {NULL, NULL}},
    {"Proxy", "KeyboardHookThread", 0, 1, 1, false, {L"键盘钩子单独线程", L"Keyboard hook on its own thread"},
     {L"关掉后切出去打字可能卡；快捷键出问题才关", L"On: typing in other programs stays smooth; turn it off only if Alt+Enter or hotkeys misbehave"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Proxy", "LeaderScenes", 0, 2, 0, false, {L"领袖 3D 场景（占内存）", L"Leader 3D scenes (memory)"},
     {L"全部加载最占内存，大后期更容易内存不足崩溃", L"Not shown = the least memory (default); when needed = loaded at the diplomacy screen; all = loaded at the start, likelier to run out of memory late in a game"},
     {kLblLeaderZh, kLblLeaderEn}},
    {"Extras", "EnableVisualAdditions", 0, 1, 0, false, {L"额外外观效果（总开关）", L"Extra visuals (master)"},
     {L"关掉后驻军、泊船、道路样式等额外外观全部关闭", L"On: garrisons, moored ships, road looks and more; off: all of them off (default)"},
     {kLblOnOffZh, kLblOnOffEn}},
    {"Logs", "KeepRuns", 1, 100, 3, false, {L"保留几份日志（占硬盘）", L"Diagnostic logs kept (disk space)"},
     {L"数字越大越占硬盘（每份几十 MB）", L"Bigger takes more disk (tens of MB each): 1 when the disk is tight, 10 when you send us a report"},
     {NULL, NULL}},
    {"CIV5MPDLL", "CrashMiniDumps", 0, 2, 1, true, {L"崩溃时记录内存（占硬盘）", L"Memory dump on a crash (disk space)"},
     {L"完整内存可能几个 GB，只在我们要你开时用", L"None = no disk use; small file (recommended) = tens of MB, enough to diagnose; whole memory = several GB, only when we ask for it"},
     {kLblDumpZh, kLblDumpEn}},
};
static const int kAdvCount = (int)(sizeof(kAdvRows) / sizeof(kAdvRows[0]));

static HFONT GuiMessageFont()
{
    NONCLIENTMETRICSW ncm;
    ncm.cbSize = sizeof(ncm);
    HFONT f = NULL;
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) f = CreateFontIndirectW(&ncm.lfMessageFont);
    if (!f) f = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    return f;
}

static std::wstring AdvNum(int v)
{
    return v >= 0 ? Num((unsigned long)v) : (std::wstring(L"-") + Num((unsigned long)(-v)));
}

static bool AdvHasLabels(const AdvRow& r) { return r.labels[0] != NULL; }

// The value in force: the file's line if it has one in range, else the default (as the options parser does).
static int AdvCurrent(const std::wstring& cfg, const std::wstring& opt, const AdvRow& r, bool* deciding)
{
    if (deciding) *deciding = false;
    if (r.cfgIni) return (int)GetPrivateProfileIntW(L"CIV5MPDLL", Widen(r.key).c_str(), r.defV, cfg.c_str());
    std::string t;
    if (!ReadSmallFile(opt, &t, false)) return r.defV;
    return cfgini::OptionValue(t, r.key, r.minV, r.maxV, r.defV, deciding);
}

static int AdvReadControl(const AdvRow& r, HWND h)
{
    if (AdvHasLabels(r))
    {
        const LRESULT i = SendMessageW(h, CB_GETCURSEL, 0, 0);
        const int v = r.minV + (int)(i < 0 ? (r.defV - r.minV) : i);
        return v < r.minV ? r.minV : (v > r.maxV ? r.maxV : v);
    }
    wchar_t b[32] = L"";
    GetWindowTextW(h, b, 32);
    return (int)wcstol(b, NULL, 10);
}

static void AdvFillControl(const AdvRow& r, HWND h, int v)
{
    if (AdvHasLabels(r)) SendMessageW(h, CB_SETCURSEL, (WPARAM)(v - r.minV), 0);
    else SetWindowTextW(h, AdvNum(v).c_str());
}

// One changed row: the options file through cfgini's placing rules, config.ini through the Win32 profile API.
static bool AdvWrite(const std::wstring& cfg, const std::wstring& opt, const AdvRow& r, int v, std::wstring* err)
{
    if (r.cfgIni)
    {
        const std::wstring t = AdvNum(v);
        if (!WritePrivateProfileStringW(L"CIV5MPDLL", Widen(r.key).c_str(), t.c_str(), cfg.c_str()))
        {
            *err = L"config.ini: error " + Num((unsigned long)GetLastError());
            return false;
        }
        return true;
    }
    const cfgini::Result res = cfgini::SetOptionLine(opt, r.section, r.key, v);
    if (!res.ok)
    {
        *err = Widen(res.error);
        return false;
    }
    return true;
}

struct AdvState
{
    HWND hwnd, parent;
    int lang;
    std::wstring cfg, opt;
    std::vector<HWND> ctl;   // one control per row, in kAdvRows' order
    std::vector<int> orig;   // what it showed when the window opened
};

static const int kIdAdvSave = 2001, kIdAdvCancel = 2002, kIdAdvMore = 2003;

static void AdvOpenFile(const AdvState& a)
{
    if (GetFileAttributesW(a.opt.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        MessageBoxW(a.hwnd, kGuiAdvNoFile[a.lang], kGuiAdvTitle[a.lang], MB_OK | MB_ICONINFORMATION);
        return;
    }
    const HINSTANCE r = ShellExecuteW(NULL, L"open", a.opt.c_str(), NULL, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32)
    {
        // No handler for .ini: show it in Explorer with its folder, and say the path.
        wchar_t b[1024];
        _snwprintf_s(b, 1024, _TRUNCATE, L"%s\r\n\r\n%s", kGuiAdvTitle[a.lang], a.opt.c_str());
        MessageBoxW(a.hwnd, b, kGuiAdvTitle[a.lang], MB_OK | MB_ICONINFORMATION);
        ShellExecuteW(NULL, L"open", L"explorer.exe", (L"/select,\"" + a.opt + L"\"").c_str(), NULL, SW_SHOWNORMAL);
    }
}

static void AdvSave(AdvState& a)
{
    unsigned written = 0;
    std::wstring failed;
    for (int i = 0; i < kAdvCount; ++i)
    {
        const AdvRow& r = kAdvRows[i];
        const int v = AdvReadControl(r, a.ctl[i]);
        if (v == a.orig[i]) continue;
        if (v < r.minV || v > r.maxV)
        {
            failed += std::wstring(L"\r\n  ") + r.title[a.lang] + L" = " + AdvNum(v) + L"  (" + AdvNum(r.minV) + L".." +
                      AdvNum(r.maxV) + L")";
            continue;
        }
        std::wstring err;
        if (!AdvWrite(a.cfg, a.opt, r, v, &err))
        {
            failed += std::wstring(L"\r\n  ") + r.title[a.lang] + L": " + err;
            continue;
        }
        ++written;
    }
    wchar_t msg[512];
    if (written) _snwprintf_s(msg, 512, _TRUNCATE, kGuiAdvSaved[a.lang], written);
    else _snwprintf_s(msg, 512, _TRUNCATE, L"%s", kGuiAdvNothing[a.lang]);
    std::wstring all = msg;
    if (!failed.empty()) all += std::wstring(kGuiAdvNotWritten[a.lang]) + failed;
    else if (written) all += std::wstring(L"\r\n\r\n") + kGuiAdvRestart[a.lang];
    MessageBoxW(a.hwnd, all.c_str(), kGuiAdvTitle[a.lang], MB_OK | (failed.empty() ? MB_ICONINFORMATION : MB_ICONWARNING));
}

static LRESULT CALLBACK AdvProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    AdvState* a = (AdvState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        a = (AdvState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)a);
        a->hwnd = hwnd;
        HINSTANCE inst = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
        HFONT font = GuiMessageFont();
        UINT dpi = 96;
        HDC dc = GetDC(NULL);
        if (dc) { dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); }
        RECT rc;
        GetClientRect(hwnd, &rc);
        const int m = MulDiv(12, dpi, 96), rowH = MulDiv(30, dpi, 96), bh = MulDiv(30, dpi, 96);
        const int ctlX = MulDiv(190, dpi, 96), ctlW = MulDiv(150, dpi, 96), descX = MulDiv(350, dpi, 96);
        HWND intro = CreateWindowExW(0, L"STATIC", kGuiAdvIntro[a->lang], WS_CHILD | WS_VISIBLE | SS_LEFT, m, m,
                                     rc.right - 2 * m, MulDiv(36, dpi, 96), hwnd, NULL, inst, NULL);
        const int y0 = m + MulDiv(44, dpi, 96);
        for (int i = 0; i < kAdvCount; ++i)
        {
            const AdvRow& r = kAdvRows[i];
            const int y = y0 + i * rowH;
            HWND t = CreateWindowExW(0, L"STATIC", r.title[a->lang], WS_CHILD | WS_VISIBLE | SS_LEFT, m,
                                     y + MulDiv(7, dpi, 96), MulDiv(172, dpi, 96), MulDiv(20, dpi, 96), hwnd, NULL,
                                     inst, NULL);
            HWND d = CreateWindowExW(0, L"STATIC", r.desc[a->lang], WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     m + descX, y + MulDiv(7, dpi, 96), rc.right - m - (m + descX), MulDiv(20, dpi, 96),
                                     hwnd, NULL, inst, NULL);
            HWND c;
            if (AdvHasLabels(r))
            {
                c = CreateWindowExW(0, L"COMBOBOX", NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST |
                                                         WS_VSCROLL,
                                    m + ctlX, y + MulDiv(3, dpi, 96), ctlW, MulDiv(120, dpi, 96), hwnd,
                                    (HMENU)(INT_PTR)(3000 + i), inst, NULL);
                for (int v = r.minV; v <= r.maxV; ++v)
                    SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)r.labels[a->lang][v - r.minV]);
            }
            else
                c = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_RIGHT, m + ctlX,
                                    y + MulDiv(5, dpi, 96), ctlW, MulDiv(22, dpi, 96), hwnd, (HMENU)(INT_PTR)(3000 + i),
                                    inst, NULL);
            SendMessageW(t, WM_SETFONT, (WPARAM)font, TRUE);
            SendMessageW(d, WM_SETFONT, (WPARAM)font, TRUE);
            SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
            a->ctl.push_back(c);
            a->orig.push_back(AdvCurrent(a->cfg, a->opt, r, NULL));
            AdvFillControl(r, c, a->orig.back());
        }
        SendMessageW(intro, WM_SETFONT, (WPARAM)font, TRUE);
        const int by = rc.bottom - m - bh;
        HWND hint = CreateWindowExW(0, L"STATIC", kGuiAdvRestart[a->lang], WS_CHILD | WS_VISIBLE | SS_LEFT, m,
                                    by - MulDiv(24, dpi, 96), rc.right - 2 * m, MulDiv(20, dpi, 96), hwnd, NULL, inst,
                                    NULL);
        HWND more = CreateWindowExW(0, L"BUTTON", kGuiAdvMore[a->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                                                         BS_PUSHBUTTON,
                                    m, by, MulDiv(220, dpi, 96), bh, hwnd, (HMENU)(INT_PTR)kIdAdvMore, inst, NULL);
        HWND cancel = CreateWindowExW(0, L"BUTTON", kGuiAdvCancel[a->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                                                             BS_PUSHBUTTON,
                                      rc.right - m - MulDiv(96, dpi, 96) - MulDiv(8, dpi, 96) - MulDiv(124, dpi, 96),
                                      by, MulDiv(96, dpi, 96), bh, hwnd, (HMENU)(INT_PTR)kIdAdvCancel, inst, NULL);
        HWND save = CreateWindowExW(0, L"BUTTON", kGuiAdvSave[a->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                                                         BS_DEFPUSHBUTTON,
                                    rc.right - m - MulDiv(124, dpi, 96), by, MulDiv(124, dpi, 96), bh, hwnd,
                                    (HMENU)(INT_PTR)kIdAdvSave, inst, NULL);
        SendMessageW(hint, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(more, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(cancel, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(save, WM_SETFONT, (WPARAM)font, TRUE);
        return 0;
    }
    case WM_COMMAND:
    {
        if (!a) return 0;
        const int id = LOWORD(wp);
        if (id == kIdAdvSave) { AdvSave(*a); DestroyWindow(hwnd); }
        else if (id == kIdAdvCancel) DestroyWindow(hwnd);
        else if (id == kIdAdvMore) AdvOpenFile(*a);
        return 0;
    }
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY: return 0;   // the loop in GuiAdvanced watches the window, not a quit message
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// The modal window behind the fourth button: closes on Save/Cancel/close, never touches the caller's message loop.
static void GuiAdvanced(MainGuiState& g)
{
    AdvState a;
    a.parent = g.hwnd;
    a.lang = g.lang;
    a.cfg = g.cfg;
    a.opt = g.opt;
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = AdvProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"Sp64HelperAdvanced";
    RegisterClassW(&wc);
    UINT dpi = 96;
    HDC dc = GetDC(NULL);
    if (dc) { dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); }
    const int W = MulDiv(760, dpi, 96);
    const int H = MulDiv(12, dpi, 96) + MulDiv(44, dpi, 96) + kAdvCount * MulDiv(30, dpi, 96) +
                  MulDiv(8 + 24 + 8 + 30 + 12, dpi, 96);
    RECT r = {0, 0, W, H};
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE);
    const int ww = r.right - r.left, wh = r.bottom - r.top;
    RECT pr;
    GetWindowRect(g.hwnd, &pr);
    const int x = pr.left + ((pr.right - pr.left) - ww) / 2, y = pr.top + ((pr.bottom - pr.top) - wh) / 2;
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, kGuiAdvTitle[g.lang],
                                WS_CAPTION | WS_SYSMENU | WS_POPUP, x, y, ww, wh, g.hwnd, NULL, wc.hInstance, &a);
    if (!hwnd) return;
    EnableWindow(g.hwnd, FALSE);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
    for (;;)
    {
        if (!IsWindow(hwnd)) break;
        MSG msg;
        if (!PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            WaitMessage();
            continue;
        }
        if (msg.message == WM_QUIT)
        {
            PostQuitMessage(0);
            break;
        }
        if (!IsDialogMessageW(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(g.hwnd, TRUE);
    SetActiveWindow(g.hwnd);
}

// The same list without the window (rule 14: the tests read the values through --no-ui).
static int CmdSettings(const std::wstring& cfg, const std::wstring& opt, bool noUi)
{
    (void)noUi;
    std::string t;
    const bool have = ReadSmallFile(opt, &t, false);
    Out(L"settings: " + opt + (have ? L"" : std::wstring(L" (not created yet: the defaults are shown)")));
    for (int i = 0; i < kAdvCount; ++i)
    {
        const AdvRow& r = kAdvRows[i];
        bool dec = false;
        const int v = AdvCurrent(cfg, opt, r, &dec);
        Out(L"settings: " + std::wstring(r.title[g_lang]) + L"  [" + Widen(r.cfgIni ? "config.ini" : r.section) + L"/" +
            Widen(r.key) + L"] = " + AdvNum(v) + L" (" + AdvNum(r.minV) + L".." + AdvNum(r.maxV) + L", default " +
            AdvNum(r.defV) + L")" + (dec ? L", a line of the file decides it" : L""));
    }
    return 0;
}

static LRESULT CALLBACK GuiProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    MainGuiState* g = (MainGuiState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg)
    {
    case WM_CREATE:
    {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        g = (MainGuiState*)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)g);
        g->hwnd = hwnd;
        HINSTANCE inst = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
        HFONT font = NULL;
        NONCLIENTMETRICSW ncm;
        ncm.cbSize = sizeof(ncm);
        if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) font = CreateFontIndirectW(&ncm.lfMessageFont);
        if (!font) font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        UINT dpi = 96;
        HDC dc = GetDC(NULL);
        if (dc) { dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); }
        const int m = MulDiv(12, dpi, 96), bh = MulDiv(34, dpi, 96);
        g->combo = CreateWindowExW(0, L"COMBOBOX", NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                   MulDiv(70, dpi, 96), m, MulDiv(150, dpi, 96), MulDiv(200, dpi, 96),
                                   hwnd, (HMENU)(INT_PTR)1001, inst, NULL);
        SendMessageW(g->combo, CB_ADDSTRING, 0, (LPARAM)L"简体中文");
        SendMessageW(g->combo, CB_ADDSTRING, 0, (LPARAM)L"English");
        SendMessageW(g->combo, CB_SETCURSEL, (WPARAM)g->lang, 0);
        g->label = CreateWindowExW(0, L"STATIC", kGuiLangLabel[g->lang], WS_CHILD | WS_VISIBLE,
                                   m, m + MulDiv(6, dpi, 96), MulDiv(50, dpi, 96), MulDiv(20, dpi, 96),
                                   hwnd, NULL, inst, NULL);
        g->status = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                                    m, m + MulDiv(46, dpi, 96), MulDiv(400, dpi, 96), MulDiv(40, dpi, 96),
                                    hwnd, (HMENU)(INT_PTR)1002, inst, NULL);
        g->logStatus = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                                       m, m + MulDiv(92, dpi, 96), MulDiv(400, dpi, 96), MulDiv(20, dpi, 96),
                                       hwnd, (HMENU)(INT_PTR)1006, inst, NULL);
        // 2026-12-11: the button grid, clockwise from the top left - report, switch, logging, advanced settings.
        g->btnLog = CreateWindowExW(0, L"BUTTON", kGuiLogLabel[g->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    m, m + MulDiv(118, dpi, 96), MulDiv(190, dpi, 96), bh,
                                    hwnd, (HMENU)(INT_PTR)1003, inst, NULL);
        g->btnSwitch = CreateWindowExW(0, L"BUTTON", kGuiSwitchLabel[g->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                       m + MulDiv(200, dpi, 96), m + MulDiv(118, dpi, 96), MulDiv(190, dpi, 96), bh,
                                       hwnd, (HMENU)(INT_PTR)1004, inst, NULL);
        g->btnLogToggle = CreateWindowExW(0, L"BUTTON", kGuiLogToggle[g->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                          m, m + MulDiv(160, dpi, 96), MulDiv(190, dpi, 96), bh,
                                          hwnd, (HMENU)(INT_PTR)1005, inst, NULL);
        g->btnAdvanced = CreateWindowExW(0, L"BUTTON", kGuiAdvancedLabel[g->lang], WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                                                                      BS_PUSHBUTTON,
                                         m + MulDiv(200, dpi, 96), m + MulDiv(160, dpi, 96), MulDiv(190, dpi, 96), bh,
                                         hwnd, (HMENU)(INT_PTR)1007, inst, NULL);
        SendMessageW(g->combo, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g->label, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g->status, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g->logStatus, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g->btnLog, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g->btnSwitch, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g->btnLogToggle, WM_SETFONT, (WPARAM)font, TRUE);   // 2026-12-11: this one had no font at all
        SendMessageW(g->btnAdvanced, WM_SETFONT, (WPARAM)font, TRUE);
        GuiApplyText(*g);
        return 0;
    }
    case WM_COMMAND:
    {
        if (!g) return 0;
        const int id = LOWORD(wp), code = HIWORD(wp);
        if (id == 1001 && code == CBN_SELCHANGE)
        {
            g->lang = (int)SendMessageW(g->combo, CB_GETCURSEL, 0, 0);
            g_lang = g->lang;
            GuiApplyText(*g);
        }
        else if (id == 1003) GuiGenerateLog(*g);
        else if (id == 1004) GuiSwitch(*g);
        else if (id == 1005) GuiToggleLog(*g);
        else if (id == 1007) GuiAdvanced(*g);
        return 0;
    }
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// Where a new window goes (2026-12-11): the middle of the work area of the monitor the pointer is on, so neither the
// taskbar nor a second screen's edge cuts it off. The main window used to open at (100, 100), the top left corner.
static void GuiCenterOnScreen(int ww, int wh, int* px, int* py)
{
    POINT pt;
    if (!GetCursorPos(&pt))
    {
        pt.x = 0;
        pt.y = 0;
    }
    RECT work;
    MONITORINFO mi;
    mi.cbSize = sizeof(mi);
    const HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (mon && GetMonitorInfoW(mon, &mi))
        work = mi.rcWork;
    else
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = work.left + ((work.right - work.left) - ww) / 2;
    int y = work.top + ((work.bottom - work.top) - wh) / 2;
    *px = x < work.left ? work.left : x;
    *py = y < work.top ? work.top : y;
}

static int ShowMainGui(const std::wstring& cfg, const std::wstring& ini, const std::wstring& opt)
{
    MainGuiState g;
    g_lang = 0;
    g.lang = 0;
    g.hwnd = g.combo = g.label = g.status = g.logStatus = g.btnLog = g.btnLogToggle = g.btnSwitch = g.btnAdvanced = NULL;
    g.cfg = cfg;
    g.ini = ini;
    g.opt = opt;
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = GuiProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    // Plan A of the 360 false-positive plan: the icon of sp64helper.rc (resource id 1) titles the window and the taskbar;
    // IDI_APPLICATION stays the fallback for a build that ran without the .rc step.
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"Sp64HelperGui";
    RegisterClassW(&wc);
    UINT dpi = 96;
    HDC dc = GetDC(NULL);
    if (dc) { dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); }
    const int W = MulDiv(430, dpi, 96), H = MulDiv(220, dpi, 96);
    RECT r = {0, 0, W, H};
    AdjustWindowRect(&r, WS_CAPTION | WS_SYSMENU, FALSE);
    int x = 0, y = 0;
    GuiCenterOnScreen(r.right - r.left, r.bottom - r.top, &x, &y);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, kGuiWindowTitle[g.lang],
                                WS_CAPTION | WS_SYSMENU | WS_POPUP, x, y, r.right - r.left, r.bottom - r.top,
                                NULL, NULL, wc.hInstance, &g);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

}  // namespace

int main()  // narrow entry: a wide one does not link with VC9 libcmt + lld (release-driver.md W3c.3); CommandLineToArgvW
{
	// Output goes to inherited handles (a test's pipe); started from a console, to that console.
	HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
	bool console = so != NULL && so != INVALID_HANDLE_VALUE;
	if (!console && AttachConsole(ATTACH_PARENT_PROCESS))
	{
		FILE* f = NULL;
		freopen_s(&f, "CONOUT$", "w", stdout);
		console = true;
	}
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	// Ticket 0861: started with no argument and no console (a double-click in Explorer, where the usage lines would go
	// nowhere): ask whether to make the diagnostic report. With a console or an output handle: the usage, as before.
	if (argv && argc < 2 && !console)
	{
		std::wstring cfg;
		LocalFree(argv);
		if (!cfgini::ConfigIniPath(&cfg))
		{
			MessageBoxW(NULL, L"找不到 Documents 文件夹，因此无法打开界面。",
			            L"Super Power 64 位补丁", MB_OK | MB_ICONWARNING);
			return 2;
		}
		return ShowMainGui(cfg, FullPath(ExeDir() + L"\\sp64proxy.ini"), FullPath(cfgini::OptionsIniPath(cfg)));
	}
	if (!argv || argc < 2) return Usage();
	std::wstring verb = argv[1];
	std::wstring report, options, cfg, opt, choice = L"close";
	unsigned long pid = 0, deadline = kDefaultDeadlineS;
	bool noUi = false, havePid = false;
	// ticket 4931: "visual-additions on|off|status" takes only --vp64-options and --config
	const bool visual = verb == L"visual-additions";
	std::wstring sub;
	if (visual)
	{
		sub = argc >= 3 ? argv[2] : L"";
		if (sub != L"on" && sub != L"off" && sub != L"status")
		{
			LocalFree(argv);
			return Usage();
		}
	}
	for (int i = visual ? 3 : 2; i < argc; ++i)
	{
		std::wstring a = argv[i];
		bool val = i + 1 < argc;
		if (visual && a != L"--vp64-options" && a != L"--config")
		{
			LocalFree(argv);
			return Usage();
		}
		if (a == L"--report" && val) report = argv[++i];
		else if (a == L"--options" && val) options = argv[++i];
		else if (a == L"--config" && val) cfg = argv[++i];
		else if (a == L"--vp64-options" && val) opt = argv[++i];
		else if (a == L"--no-ui") noUi = true;
		else if (a == L"--no-ui-choice" && val) choice = argv[++i];
		else if (a == L"--pid" && val && ParseUlong(argv[i + 1], &pid)) havePid = true, ++i;
		else if (a == L"--deadline-s" && val && ParseUlong(argv[i + 1], &deadline)) ++i;
		else return Usage();
	}
	if (options.empty())
	{
		options = ExeDir() + L"\\sp64proxy.ini";
		if (!IsFileW(options)) options = ExeDir() + L"\\vpproxy.ini";   // 旧部署只有 vpproxy.ini
	}
	options = FullPath(options);
	bool cfgVerb = verb == L"on" || verb == L"off" || verb == L"status" || verb == L"failed" || verb == L"report" ||
	               verb == L"settings";   // 2026-12-11: settings reads (and the window edits) SP64Options.ini
	if (cfgVerb && cfg.empty() && !cfgini::ConfigIniPath(&cfg))
	{
		Out(L"error: the Documents folder cannot be found; give --config");
		return 2;
	}
	if (visual && opt.empty() && cfg.empty() && !cfgini::ConfigIniPath(&cfg))
	{
		Out(L"error: the Documents folder cannot be found; give --vp64-options or --config");
		LocalFree(argv);
		return 2;
	}
	if ((cfgVerb || visual) && opt.empty()) opt = cfgini::OptionsIniPath(cfg);  // issue 0030: SP64_OPTIONS, else beside config.ini
	if (!opt.empty()) opt = FullPath(opt);
	int rc;
	if (visual) rc = CmdVisualAdditions(sub, opt);
	else if (verb == L"settings") rc = CmdSettings(cfg, opt, noUi);
	else if (verb == L"on" && report.empty() && !havePid) rc = CmdOn(cfg, options, opt);
	else if (verb == L"off" && report.empty() && !havePid) rc = CmdOff(cfg, options, opt);
	else if (verb == L"status" && report.empty() && !havePid) rc = CmdStatus(cfg, options, opt);
	else if (verb == L"report" && report.empty() && !havePid && choice == L"close")   // ticket 0861
		rc = CmdReport(cfg, options, opt, noUi, false);
	else if (verb == L"failed" && havePid && pid != 0 && !report.empty() &&
	         (choice == L"open" || choice == L"close" || choice == L"remove"))
		rc = CmdFailed(pid, report, cfg, options, opt, deadline, noUi, choice);
	else if (verb == L"popup" && !report.empty() && !havePid && (choice == L"open" || choice == L"close"))
	{
		Popup p;
		// Issue 0361: a server death in a game ends the EXE (the proxy's on_server_death=exit), so the boot fallback's
		// "goes on as the normal (32-bit) game" would contradict the summary line under it.
		const std::string stage = ReportStage(FullPath(report));
		if (stage == "server-death")
			p.lines.push_back(L"The 64-bit part of the patch stopped during the game, so the game had to end.");
		// Ticket 0681: a save made with other mods (the server's code save-mod-mismatch); the server's summary follows
		else if (stage == kStageSaveMods)
			p.lines.push_back(kSaveModsHead);
		// Ticket 0354: the server refused a save of the other DLL variant (22 / 43 civilizations); the summary line under
		// this one names both versions.
		else if (stage == "save-variant")
			p.lines.push_back(L"This save cannot be loaded with the installed version of the Super Power 64-bit patch, so the game had to end.");
		// Ticket 0418: the EXE itself crashed (an exception exit code); the 64-bit server, still running, wrote the report.
		else if (stage == "exe-crash")
			p.lines.push_back(L"The game itself crashed (the game's own process, not the 64-bit server), so the game had to end.");
		// Ticket 0422: the DLL inside the 64-bit server stopped on a failed check (the server wrote the report; the summary
		// line under this one names the check).
		else if (stage == "dll-fatal")
			p.lines.push_back(L"The game stopped on an internal check in the game's DLL, so the game had to end.");
		// Ticket 0863: the game was started in its DirectX 9 or Touch version (config.ini stock: it goes on as 32-bit)
		else if (stage == kStageNotDx11)
			p.lines.push_back(kNotDx11Head);
		else
			p.lines.push_back(L"The 64-bit part of the patch could not run. This game goes on as the normal (32-bit) game.");
		ReportLines(p, report, options);
		Show(p, noUi, choice);
		rc = p.reportExists ? 0 : 1;
	}
	else rc = Usage();
	LocalFree(argv);
	return rc;
}
