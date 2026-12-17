// srv_savecheck.cpp - vp64 patch (2026-12-17): the pure part of the server's post-save check (srv_savecheck.h).
// Check, 1 MB engine retry, 64-bit self-save, warn. No server dependency beyond srv_civ5save.cpp + zlib.
#include "srv_savecheck.h"
#include "srv_civ5save.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <vector>
#include <zlib.h>

namespace SrvSaveCheck
{
namespace
{
// A log line; 2048 bytes is enough for a UTF-8 save path (up to 3 bytes per wide char) plus the message, and
// vsnprintf truncates instead of aborting if a path is longer than that.
std::string Fmt(const char* szFormat, ...)
{
	char sz[2048];
	va_list ap;
	va_start(ap, szFormat);
	vsnprintf(sz, sizeof(sz), szFormat, ap);
	va_end(ap);
	sz[sizeof(sz) - 1] = '\0';
	return sz;
}

struct SaveCand
{
	std::wstring path;
	unsigned long long ft;
};

void ScanSaves(const std::wstring& dir, int depth, std::vector<SaveCand>& out)
{
	// vp64 patch (2026-12-17): the cap stops the recursion only, never a root: a Saves folder with more than 500 files
	// must not hide the ModdedSaves root.
	if(depth > 3 || (depth > 0 && out.size() > 500))
		return;
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW((dir + L"\\*.Civ5Save").c_str(), &fd);
	if(h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				continue;
			SaveCand c;
			c.path = dir + L"\\" + fd.cFileName;
			c.ft = ((unsigned long long)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
			out.push_back(c);
		} while(FindNextFileW(h, &fd));
		FindClose(h);
	}
	h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
	if(h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if(!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.')
				continue;
			ScanSaves(dir + L"\\" + fd.cFileName, depth + 1, out);
		} while(FindNextFileW(h, &fd));
		FindClose(h);
	}
}

bool ReadFileW(const wchar_t* wszPath, std::string& data)
{
	FILE* f = NULL;
	if(_wfopen_s(&f, wszPath, L"rb") || !f)
		return false;
	data.clear();
	if(fseek(f, 0, SEEK_END) != 0)
	{
		fclose(f);
		return false;
	}
	const long n = ftell(f);
	if(n < 0 || n > (long)(512u << 20) || fseek(f, 0, SEEK_SET) != 0)
	{
		fclose(f);
		return false;
	}
	data.resize((size_t)n);
	const size_t got = n ? fread(&data[0], 1, (size_t)n, f) : 0;
	fclose(f);
	return got == (size_t)n;
}

// vp64 patch (2026-12-17): the checks run in order (1 = the engine's file, 2 = the 1 MB retry's, 3 = the 64-bit
// self-saved file) and a later one is reached only when the earlier one failed. Each mode therefore forces every
// check up to its own: "second" has to fail check 1 too, or it would never be reached; "third" fails all three.
bool ForcedFail(const std::string& mode, int attempt)
{
	if(mode == "all" || mode == "third") return true;
	if(mode == "second") return attempt <= 2;
	if(mode == "first") return attempt == 1;
	return false;
}
}  // namespace

unsigned long long FileTimeNow()
{
	FILETIME ft;
	GetSystemTimeAsFileTime(&ft);
	return ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}

std::string ToUtf8(const std::wstring& wstr)
{
	if(wstr.empty())
		return std::string();
	const int n = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), NULL, 0, NULL, NULL);
	if(n <= 0)
		return std::string();
	std::string s((size_t)n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), &s[0], n, NULL, NULL);
	return s;
}

bool NewestSaveSince(const std::wstring& wstrUserDir, unsigned long long sinceFt, std::wstring& wstrPath,
                     std::string& why)
{
	static const wchar_t* const kRoots[2] = {L"Saves", L"ModdedSaves"};
	std::vector<SaveCand> cands;
	for(int r = 0; r < 2; ++r)
		ScanSaves(wstrUserDir + L"\\" + kRoots[r], 0, cands);
	int best = -1;
	for(size_t i = 0; i < cands.size(); ++i)
		if(cands[i].ft >= sinceFt && (best < 0 || cands[i].ft > cands[best].ft))
			best = (int)i;
	if(best < 0)
	{
		why = "no .Civ5Save written since the save call";
		wstrPath.clear();
		return false;
	}
	wstrPath = cands[best].path;
	return true;
}

bool ValidatePath(const wchar_t* wszPath, std::string& why, unsigned long long* pBodyBytes, unsigned int* pPieces)
{
	why.clear();
	if(pBodyBytes) *pBodyBytes = 0;
	if(pPieces) *pPieces = 0;
	std::string file;
	if(!ReadFileW(wszPath, file))
	{
		why = "cannot read the save file";
		return false;
	}
	if(file.size() < 64)
	{
		why = "the save file is too short";
		return false;
	}
	Civ5SaveParts parts;
	if(!Civ5Split(file, parts, why))
		return false;
	if(parts.pieces.empty())
	{
		why = "the save has no body pieces";
		return false;
	}
	z_stream z;
	memset(&z, 0, sizeof(z));
	if(inflateInit(&z) != Z_OK)
	{
		why = "inflateInit failed";
		return false;
	}
	std::vector<unsigned char> buf(1 << 20);
	unsigned long long total = 0;
	bool ok = true;
	for(size_t i = 0; ok && i < parts.pieces.size(); ++i)
	{
		z.next_in = (Bytef*)(file.data() + parts.pieces[i].first);
		z.avail_in = (uInt)parts.pieces[i].second;
		const int flush = i + 1 == parts.pieces.size() ? Z_SYNC_FLUSH : Z_NO_FLUSH;
		do
		{
			z.next_out = &buf[0];
			z.avail_out = (uInt)buf.size();
			const int rc = inflate(&z, flush);
			if(rc != Z_OK && rc != Z_BUF_ERROR && rc != Z_STREAM_END)
			{
				char sz[160];
				sprintf_s(sz, "inflate error %d (%s) in piece %zu", rc, z.msg ? z.msg : "", i);
				why = sz;
				ok = false;
				break;
			}
			total += (unsigned long long)(buf.size() - z.avail_out);
			if(rc == Z_STREAM_END)
				break;
		} while(z.avail_in > 0 || z.avail_out == 0);
	}
	inflateEnd(&z);
	if(!ok)
		return false;
	if(total == 0)
	{
		why = "the save body is empty";
		return false;
	}
	if(pBodyBytes) *pBodyBytes = total;
	if(pPieces) *pPieces = (unsigned int)parts.pieces.size();
	return true;
}

std::string FaultMode(const std::wstring& wstrUserDir)
{
	std::string mode;
	if(!wstrUserDir.empty())
	{
		std::string data;
		const std::wstring path = wstrUserDir + L"\\SP64\\save-check-fault.txt";
		if(ReadFileW(path.c_str(), data))
		{
			char s[16] = {};
			size_t i = 0;
			while(i + 1 < sizeof(s) && i < data.size() && data[i] != '\r' && data[i] != '\n' && data[i] != ' ')
				s[i] = data[i], ++i;
			s[i] = 0;
			mode = s;
		}
	}
	if(mode.empty())
	{
		char s[16] = {};
		const DWORD n = GetEnvironmentVariableA("VPPROXY_SAVE_CHECK_FAULT", s, sizeof(s));
		if(n > 0)
			mode = s;
	}
	return mode;
}

void After(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what, unsigned long long startedFt,
           RedoFn redo, void* pCtx)
{
	if(wstrUserDir.empty())
	{
		hooks.log(Fmt("save check: %s: no player folder; skipped", what).c_str());
		return;
	}
	const std::string mode = FaultMode(wstrUserDir);
	std::wstring path1;
	std::string why1;
	unsigned long long bytes1 = 0;
	unsigned int pieces1 = 0;
	bool ok1 = false;
	if(!NewestSaveSince(wstrUserDir, startedFt, path1, why1))
	{
		hooks.log(Fmt("save check: %s: no new .Civ5Save (%s); skipped", what, why1.c_str()).c_str());
		return;
	}
	if(ForcedFail(mode, 1))
		why1 = "fault injection";
	else
		ok1 = ValidatePath(path1.c_str(), why1, &bytes1, &pieces1);
	const std::string u8path1 = ToUtf8(path1);
	if(ok1)
	{
		hooks.log(Fmt("save check: %s: %s OK: body %llu bytes in %u piece(s)", what, u8path1.c_str(), bytes1, pieces1)
		              .c_str());
		return;
	}
	hooks.log(Fmt("save check: %s: %s FAILED: %s; retrying with 1 MB chunks", what, u8path1.c_str(), why1.c_str())
	              .c_str());
	hooks.setChunk(1u << 20);
	const unsigned long long retryStart = FileTimeNow();
	redo(pCtx);
	hooks.setChunk(0);
	std::wstring path2;
	std::string why2;
	unsigned long long bytes2 = 0;
	unsigned int pieces2 = 0;
	bool ok2 = false;
	if(!NewestSaveSince(wstrUserDir, retryStart, path2, why2))
	{
		// A retry can overwrite the same file within the timestamp granularity: validate that path once more.
		path2 = path1;
		why2.clear();
	}
	if(ForcedFail(mode, 2))
		why2 = "fault injection";
	else
		ok2 = ValidatePath(path2.c_str(), why2, &bytes2, &pieces2);
	const std::string u8path2 = ToUtf8(path2);
	if(ok2)
	{
		hooks.log(Fmt("save check: %s: retry with 1 MB chunks OK: %s: body %llu bytes in %u piece(s)", what,
		              u8path2.c_str(), bytes2, pieces2)
		              .c_str());
		return;
	}
	hooks.log(Fmt("save check: %s: retry with 1 MB chunks FAILED: %s: %s; writing the save in the 64-bit server",
	              what, u8path2.c_str(), why2.c_str())
	              .c_str());
	// vp64 patch (2026-12-17): the 64-bit fallback. Both 32-bit attempts failed or wrote an unreadable file: serialize
	// the live game in this process and write a complete .Civ5Save over the failed file (hooks.selfSave, in the server
	// SrvSaveCiv5SaveFile), then validate that file. Only if this fails too does the warning go up.
	std::string why3 = why2;
	bool ok3 = false;
	unsigned long long bytes3 = 0;
	unsigned int pieces3 = 0;
	if(hooks.selfSave)
	{
		std::string whySelf;
		if(!hooks.selfSave(path2.c_str(), whySelf))
		{
			why3 = whySelf;
			hooks.log(Fmt("save check: %s: 64-bit save FAILED: %s; warning shown", what, why3.c_str()).c_str());
		}
		else
		{
			hooks.log(Fmt("save check: %s: 64-bit save wrote %s (%s); verifying", what, u8path2.c_str(),
			              whySelf.c_str())
			              .c_str());
			if(ForcedFail(mode, 3))
				why3 = "fault injection";
			else
				ok3 = ValidatePath(path2.c_str(), why3, &bytes3, &pieces3);
			if(ok3)
			{
				hooks.log(Fmt("save check: %s: 64-bit save OK: %s: body %llu bytes in %u piece(s)", what,
				              u8path2.c_str(), bytes3, pieces3)
				              .c_str());
				return;
			}
			hooks.log(Fmt("save check: %s: 64-bit save FAILED verification: %s: %s; warning shown", what,
			              u8path2.c_str(), why3.c_str())
			              .c_str());
		}
	}
	else
		hooks.log(Fmt("save check: %s: no 64-bit self-save available; warning shown", what).c_str());
	hooks.warn(u8path2.c_str(), why3.c_str());
}
}  // namespace SrvSaveCheck
