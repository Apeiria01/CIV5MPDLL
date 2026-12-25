// proxy_u8.h - ticket 0920: the proxy's paths are UTF-8, and every file call on them is the wide (W) call.
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
//
// The proxy runs inside the 32-bit EXE, whose code page is the system's (CP_ACP: 1252 on an English Windows, 950 on a
// Traditional Chinese one). A path read with an A call (GetModuleFileNameA, WideCharToMultiByte(CP_ACP)) loses every
// character outside that code page ('?'), and a path inside it reaches the server and SQLite as bytes they read as
// UTF-8 (fork #17: "cannot open the localization database ...\OneDrive\???\..." under CP950). So, inside the proxy:
//   - every path std::string is UTF-8, made from a wide string once (U8::FromWide, U8::ModulePath, U8::Env);
//   - every file call takes the wide form of that string (U8::Wide) through the helpers below;
//   - a string the EXE gives in its code page is converted once, where it enters (U8::FromAcp);
//   - U8::Wide reads bytes that are not valid UTF-8 in the system code page, so an older caller that still holds an
//     ANSI path keeps working as before (the ini written by hand in Notepad's ANSI, a test switch).
// server.exe has the UTF-8 code page in its manifest (server/build_server.py, UTF8_ACP_MANIFEST), so the UTF-8 text the
// proxy writes into server.cfg and the command line is what its narrow calls, the DLL's and SQLite's expect.
// research/06-tooling-and-workflows/known-crash-causes.md (ticket 0920) lists every crossing.
#pragma once
#if defined(_MSC_VER) && !defined(_SECURE_SCL)
#define _SECURE_SCL 0
#endif
#if defined(_MSC_VER) && !defined(_HAS_ITERATOR_DEBUGGING)
#define _HAS_ITERATOR_DEBUGGING 0
#endif
#include <windows.h>
#include <errno.h>
#include <stdio.h>
#include <wchar.h>
#include <string>
#include <vector>

namespace U8
{
// True when the bytes are valid UTF-8 (ASCII included).
inline bool IsUtf8(const std::string& s)
{
	if (s.empty()) return true;
	return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), NULL, 0) > 0;
}

// UTF-8 -> UTF-16; bytes that are not valid UTF-8 are read in the system code page (see the header).
inline std::wstring Wide(const std::string& s)
{
	if (s.empty()) return std::wstring();
	UINT cp = CP_UTF8;
	DWORD fl = MB_ERR_INVALID_CHARS;
	int n = MultiByteToWideChar(cp, fl, s.data(), (int)s.size(), NULL, 0);
	if (n <= 0)
	{
		cp = CP_ACP;
		fl = 0;
		n = MultiByteToWideChar(cp, fl, s.data(), (int)s.size(), NULL, 0);
	}
	std::wstring w(n > 0 ? (size_t)n : 0, L'\0');
	if (n > 0) MultiByteToWideChar(cp, fl, s.data(), (int)s.size(), &w[0], n);
	return w;
}

inline std::string FromWide(const wchar_t* w, int len)
{
	if (!w || !len || (len < 0 && !*w)) return std::string();
	if (len < 0) len = (int)wcslen(w);
	const int n = WideCharToMultiByte(CP_UTF8, 0, w, len, NULL, 0, NULL, NULL);
	std::string s(n > 0 ? (size_t)n : 0, '\0');
	if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w, len, &s[0], n, NULL, NULL);
	return s;
}
inline std::string FromWide(const std::wstring& w) { return FromWide(w.c_str(), (int)w.size()); }
inline std::string FromWide(const wchar_t* w) { return FromWide(w, -1); }

// A string the EXE gives in its (the system's) code page -> UTF-8. Characters outside that code page were lost before
// the string reached the proxy; nothing can bring them back here.
inline std::string FromAcp(const std::string& a)
{
	if (a.empty()) return std::string();
	const int n = MultiByteToWideChar(CP_ACP, 0, a.data(), (int)a.size(), NULL, 0);
	std::wstring w(n > 0 ? (size_t)n : 0, L'\0');
	if (n > 0) MultiByteToWideChar(CP_ACP, 0, a.data(), (int)a.size(), &w[0], n);
	return FromWide(w);
}

// The module's full file name in UTF-8 ("" on failure). Long paths too (the buffer grows to 32K characters).
inline std::string ModulePath(HMODULE h)
{
	std::vector<wchar_t> buf(MAX_PATH + 1);
	for (;;)
	{
		const DWORD n = GetModuleFileNameW(h, &buf[0], (DWORD)buf.size());
		if (n == 0) return std::string();
		if (n < buf.size() - 1 || buf.size() >= 32768) return FromWide(&buf[0], (int)n);
		buf.resize(buf.size() * 2);
	}
}

// An environment variable in UTF-8; false when it is not set (or empty).
inline bool Env(const char* name, std::string& out)
{
	out.clear();
	const std::wstring wn = Wide(name ? name : "");
	const DWORD need = GetEnvironmentVariableW(wn.c_str(), NULL, 0);
	if (need == 0) return false;
	std::vector<wchar_t> buf(need + 1);
	const DWORD n = GetEnvironmentVariableW(wn.c_str(), &buf[0], (DWORD)buf.size());
	if (n == 0 || n >= buf.size()) return false;
	out = FromWide(&buf[0], (int)n);
	return !out.empty();
}

inline DWORD Attributes(const std::string& p) { return GetFileAttributesW(Wide(p).c_str()); }
inline bool AttributesEx(const std::string& p, WIN32_FILE_ATTRIBUTE_DATA* a)
{
	return GetFileAttributesExW(Wide(p).c_str(), GetFileExInfoStandard, a) != 0;
}
inline bool IsFile(const std::string& p)
{
	const DWORD a = Attributes(p);
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
inline bool IsDir(const std::string& p)
{
	const DWORD a = Attributes(p);
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

// fopen_s on a UTF-8 path (_wfopen_s); the mode is ASCII ("rb", "wb", "ab", ...).
inline errno_t OpenFile(FILE** f, const std::string& path, const char* mode)
{
	if (!f) return EINVAL;
	*f = NULL;
	const std::wstring wm = Wide(mode ? mode : "");
	return _wfopen_s(f, Wide(path).c_str(), wm.c_str());
}

inline HANDLE CreateFileU8(const std::string& p, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition,
                           DWORD flags, HANDLE tmpl)
{
	return CreateFileW(Wide(p).c_str(), access, share, sa, disposition, flags, tmpl);
}
inline bool MakeDir(const std::string& p) { return CreateDirectoryW(Wide(p).c_str(), NULL) != 0; }
inline bool RemoveFile(const std::string& p) { return DeleteFileW(Wide(p).c_str()) != 0; }
inline bool RemoveDir(const std::string& p) { return RemoveDirectoryW(Wide(p).c_str()) != 0; }
inline HMODULE LoadLibraryU8(const std::string& p, DWORD flags) { return LoadLibraryExW(Wide(p).c_str(), NULL, flags); }

// One entry of a directory listing (FindFirstFileW/FindNextFileW), its name in UTF-8.
struct Entry
{
	std::string name;
	DWORD attributes;
	FILETIME lastWrite;
	unsigned long long size;
};

// Lists `pattern` (a folder followed by "\*" or "\*.log"); "." and ".." left out. False when nothing matched or the
// folder cannot be read.
inline bool List(const std::string& pattern, std::vector<Entry>& out)
{
	out.clear();
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(Wide(pattern).c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return false;
	do
	{
		if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
		Entry e;
		e.name = FromWide(fd.cFileName);
		e.attributes = fd.dwFileAttributes;
		e.lastWrite = fd.ftLastWriteTime;
		e.size = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
		out.push_back(e);
	} while (FindNextFileW(h, &fd));
	FindClose(h);
	return true;
}

// The temporary folder (GetTempPathW) in UTF-8, ending in a backslash; ".\" when Windows gives none.
inline std::string TempDir()
{
	wchar_t w[MAX_PATH + 2];
	const DWORD n = GetTempPathW(MAX_PATH + 1, w);
	if (n == 0 || n > MAX_PATH + 1) return ".\\";
	return FromWide(w, (int)n);
}
}  // namespace U8
