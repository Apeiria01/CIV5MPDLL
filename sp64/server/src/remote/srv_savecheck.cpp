// srv_savecheck.cpp - vp64 patch (2026-12-17): the pure part of the server's post-save check (srv_savecheck.h).
// Check, 1 MB engine retry, 64-bit self-save, warn. No server dependency beyond srv_civ5save.cpp + zlib.
#include "srv_savecheck.h"
#include "srv_civ5save.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <exception>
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
	try
	{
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
		// vp64 patch (2026-12-17): the game's body is one zlib stream ended by Z_SYNC_FLUSH (no final block/checksum).
		// Without this marker a prefix cut at a deflate block boundary still inflates with Z_OK and would pass the
		// check above. Every complete save ends in the four-byte empty stored block 00 00 ff ff.
		static const unsigned char kSyncFlushEnd[4] = {0, 0, 0xff, 0xff};
		const size_t lastPos = parts.pieces.back().first + parts.pieces.back().second;
		if(parts.pieces.back().second < 4 || lastPos < 4 || lastPos > file.size() ||
		   memcmp(file.data() + lastPos - 4, kSyncFlushEnd, 4) != 0)
		{
			why = "the save body is missing its zlib sync-flush end marker; the file may be truncated";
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
	catch(const std::exception& e)
	{
		why = std::string("validation threw: ") + e.what();
		return false;
	}
	catch(...)
	{
		why = "validation threw";
		return false;
	}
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

std::string LabelForPath(const char* what, const std::wstring& wstrPath)
{
	if(!what)
		return "Save";
	if(strcmp(what, "Save") != 0)
		return what;
	const size_t k = wstrPath.find_last_of(L"\\/");
	const std::wstring base = k == std::wstring::npos ? wstrPath : wstrPath.substr(k + 1);
	if(base.find(L"AutoSave") != std::wstring::npos)
		return "AutoSave";
	if(base.find(L"QuickSave") != std::wstring::npos)
		return "QuickSave";
	return "SaveGame";
}

// The 64-bit fallback: serialize the live game in this process and write a complete .Civ5Save over the failed file
// (hooks.selfSave, in the server SrvSaveCiv5SaveFile), then validate that file. Only if this fails too does the
// warning go up.
void SelfSaveAndWarn(const Hooks& hooks, const std::string& what, const std::wstring& wstrPath,
                     const std::string& strWhy, const std::string& strMode)
{
	const std::string u8path = ToUtf8(wstrPath);
	std::string why = strWhy;
	bool ok = false;
	unsigned long long bytes = 0;
	unsigned int pieces = 0;
	if(hooks.selfSave)
	{
		try
		{
			std::string whySelf;
			if(!hooks.selfSave(wstrPath.c_str(), whySelf))
			{
				why = whySelf;
				hooks.log(Fmt("save check: %s: 64-bit save FAILED: %s; warning shown", what.c_str(), why.c_str()).c_str());
			}
			else
			{
				hooks.log(Fmt("save check: %s: 64-bit save wrote %s (%s); verifying", what.c_str(), u8path.c_str(),
				              whySelf.c_str())
				              .c_str());
				if(ForcedFail(strMode, 3))
					why = "fault injection";
				else
					ok = ValidatePath(wstrPath.c_str(), why, &bytes, &pieces);
				if(ok)
				{
					hooks.log(Fmt("save check: %s: 64-bit save OK: %s: body %llu bytes in %u piece(s)", what.c_str(),
					              u8path.c_str(), bytes, pieces)
					              .c_str());
					return;
				}
				hooks.log(Fmt("save check: %s: 64-bit save FAILED verification: %s: %s; warning shown", what.c_str(),
				              u8path.c_str(), why.c_str())
				              .c_str());
			}
		}
		catch(const std::exception& e)
		{
			why = std::string("64-bit save threw: ") + e.what();
			hooks.log(Fmt("save check: %s: 64-bit save FAILED: %s; warning shown", what.c_str(), why.c_str()).c_str());
		}
		catch(...)
		{
			why = "64-bit save threw";
			hooks.log(Fmt("save check: %s: 64-bit save FAILED: %s; warning shown", what.c_str(), why.c_str()).c_str());
		}
	}
	else
		hooks.log(Fmt("save check: %s: no 64-bit self-save available; warning shown", what.c_str()).c_str());
	hooks.warn(u8path.c_str(), why.c_str());
}

volatile LONG s_lEngineSaves = 0;

void EngineSaveScopeEnter()
{
	InterlockedIncrement(&s_lEngineSaves);
}

void EngineSaveScopeLeave()
{
	InterlockedDecrement(&s_lEngineSaves);
}

bool EngineSaveActive()
{
	return InterlockedCompareExchange(&s_lEngineSaves, 0, 0) > 0;
}

bool SaveFileClosed(const wchar_t* wszPath)
{
	if(!wszPath || !*wszPath)
		return false;
	// No sharing: while the EXE (another process) holds the file open for writing, the share check fails; once it
	// closed the file this open succeeds.
	HANDLE h = CreateFileW(wszPath, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
	                       NULL);
	if(h == INVALID_HANDLE_VALUE)
		return false;
	CloseHandle(h);
	return true;
}

ExeFirstResult CheckExeSaveFirst(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what,
                                 unsigned long long startedFt, std::wstring& wstrPath, std::string& strWhy,
                                 std::string& strLabel, std::string& strMode)
{
	strLabel = what ? what : "Save";
	strWhy.clear();
	strMode.clear();
	wstrPath.clear();
	strMode = FaultMode(wstrUserDir);
	if(wstrUserDir.empty())
	{
		hooks.log(Fmt("save check: %s: no player folder; skipped", strLabel.c_str()).c_str());
		return kExeFirstSkipped;
	}
	std::string findWhy;
	if(!NewestSaveSince(wstrUserDir, startedFt, wstrPath, findWhy))
	{
		strWhy = findWhy;
		hooks.log(Fmt("save check: %s: no new .Civ5Save (%s); skipped", strLabel.c_str(), findWhy.c_str()).c_str());
		return kExeFirstSkipped;
	}
	strLabel = LabelForPath(what, wstrPath);
	unsigned long long bytes = 0;
	unsigned int pieces = 0;
	bool ok = false;
	if(ForcedFail(strMode, 1))
		strWhy = "fault injection";
	else
		ok = ValidatePath(wstrPath.c_str(), strWhy, &bytes, &pieces);
	const std::string u8path = ToUtf8(wstrPath);
	if(ok)
	{
		hooks.log(Fmt("save check: %s: %s OK: body %llu bytes in %u piece(s)", strLabel.c_str(), u8path.c_str(), bytes,
		              pieces)
		              .c_str());
		return kExeFirstOk;
	}
	hooks.log(Fmt("save check: %s: %s FAILED: %s; writing the save in the 64-bit server", strLabel.c_str(),
	              u8path.c_str(), strWhy.c_str())
	              .c_str());
	return kExeFirstFailed;
}

void FinishExeSaveFailed(const Hooks& hooks, const std::wstring& wstrPath, const std::string& strLabel,
                         const std::string& strMode, const std::string& strWhy)
{
	SelfSaveAndWarn(hooks, strLabel, wstrPath, strWhy, strMode);
}

void After(const Hooks& hooks, const std::wstring& wstrUserDir, const char* what, unsigned long long startedFt,
           RedoFn redo, void* pCtx)
{
	if(!redo)
	{
		// vp64 patch (2026-12-17): an EXE-initiated save: no engine redo (the save came from the 32-bit EXE, not from
		// the DLL's engine utility), so on failure the 64-bit self-save is the retry.
		std::wstring path;
		std::string why, label, mode;
		if(CheckExeSaveFirst(hooks, wstrUserDir, what, startedFt, path, why, label, mode) == kExeFirstFailed)
			FinishExeSaveFailed(hooks, path, label, mode, why);
		return;
	}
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
	SelfSaveAndWarn(hooks, what, path2, why2, mode);
}
}  // namespace SrvSaveCheck
