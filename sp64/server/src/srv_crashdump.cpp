// srv_crashdump.cpp - server.exe writes its own minidump on an unhandled exception (issue 3522): see srv_crashdump.h.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>	// _countof
#include <string.h>
#include <wchar.h>
#include <signal.h>	// SIGABRT (vp64 patch)
#include <exception>	// std::terminate (vp64 patch)
#include <string>		// vp64 patch

#include "srv_crashdump.h"

namespace
{
typedef BOOL(WINAPI* MiniDumpWriteDumpFn)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

// Everything the filter needs is prepared at install time: no allocation in the filter.
MiniDumpWriteDumpFn s_pfnWrite = NULL;
LPTOP_LEVEL_EXCEPTION_FILTER s_pfnPrevious = NULL;
volatile LONG s_lInstalled = 0;
volatile LONG s_lEntered = 0;
wchar_t s_wszPrefix[MAX_PATH * 2] = L"";  // <runDir>\server-<pid>-
wchar_t s_wszWritten[MAX_PATH * 2] = L"";
char s_szLine[MAX_PATH * 3 + 160] = "";
#ifdef SRV_CRASHDUMP_TEST
bool s_bTestFailWrite = false;
#endif

// vp64 patch: the text report that Filter() and the abort handlers below share.
void WriteAbortReport(const char* szKind, const char* szWhat, const void* pAddr = NULL);

// vp64 patch: one minidump writer for both the crash filter and the CRT abort handlers.
void WriteMiniDump(EXCEPTION_POINTERS* pInfo)
{
	if(InterlockedExchange(&s_lEntered, 1) != 0 || !s_pfnWrite || !s_wszPrefix[0])
	{
		return;
	}
	SYSTEMTIME t;
	GetLocalTime(&t);
	wchar_t wszDump[MAX_PATH * 2 + 32];
	wchar_t wszTmp[MAX_PATH * 2 + 40];
	_snwprintf_s(wszDump, _countof(wszDump), _TRUNCATE, L"%ls%04u%02u%02u-%02u%02u%02u.dmp", s_wszPrefix, t.wYear,
	             t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	_snwprintf_s(wszTmp, _countof(wszTmp), _TRUNCATE, L"%ls.tmp", wszDump);
	const HANDLE hFile = CreateFileW(wszTmp, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
	                                 FILE_ATTRIBUTE_NORMAL, NULL);
	if(hFile == INVALID_HANDLE_VALUE)
	{
		return;
	}
	MINIDUMP_EXCEPTION_INFORMATION kExc;
	kExc.ThreadId = GetCurrentThreadId();
	kExc.ExceptionPointers = pInfo;
	kExc.ClientPointers = FALSE;
	const MINIDUMP_TYPE eType =
	    (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules);
	BOOL bOk = s_pfnWrite(GetCurrentProcess(), GetCurrentProcessId(), hFile, eType, &kExc, NULL, NULL);
#ifdef SRV_CRASHDUMP_TEST
	if(s_bTestFailWrite)
		bOk = FALSE;
#endif
	CloseHandle(hFile);
	if(bOk && MoveFileExW(wszTmp, wszDump, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		wcscpy_s(s_wszWritten, _countof(s_wszWritten), wszDump);
	else
		DeleteFileW(wszTmp);
}

LONG WINAPI Filter(EXCEPTION_POINTERS* pInfo)
{
	// vp64 patch: the text report first (its stack is the faulting one), then the dump.
	{
		const EXCEPTION_RECORD* pRec = pInfo ? pInfo->ExceptionRecord : NULL;
		char szWhy[256];
		_snprintf_s(szWhy, _countof(szWhy), _TRUNCATE, "the exception code 0x%08lX",
		            (unsigned long)(pRec ? pRec->ExceptionCode : 0));
		WriteAbortReport("an unhandled exception (the crash filter saw it)", szWhy,
		                 pRec ? (const void*)pRec->ExceptionAddress : NULL);
	}
	// vp64 patch: only the first exception writes the dump (see WriteMiniDump).
	WriteMiniDump(pInfo);
	// As without the filter: the replaced filter decides (the C++ runtime's terminate for an escaping throw), else the
	// system's default handling ends the process with the exception code.
	if(s_pfnPrevious)
		return s_pfnPrevious(pInfo);
	return EXCEPTION_CONTINUE_SEARCH;
}
}  // namespace

const char* SrvCrashDumpInstall(const char* szRunDir)
{
	if(!szRunDir || !szRunDir[0])
	{
		strcpy_s(s_szLine, "crash dump filter NOT installed: no run folder");
		return s_szLine;
	}
	wchar_t wszDir[MAX_PATH * 2];
	if(!MultiByteToWideChar(CP_ACP, 0, szRunDir, -1, wszDir, _countof(wszDir)))
	{
		strcpy_s(s_szLine, "crash dump filter NOT installed: the run folder's name cannot be converted");
		return s_szLine;
	}
	size_t n = wcslen(wszDir);
	while(n > 0 && (wszDir[n - 1] == L'\\' || wszDir[n - 1] == L'/'))
		wszDir[--n] = 0;
	if(!s_pfnWrite)
	{
		// From System32 only (never a dbghelp.dll beside the server or in the working directory).
		HMODULE hDbg = LoadLibraryExW(L"dbghelp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
		s_pfnWrite = hDbg ? (MiniDumpWriteDumpFn)(void*)GetProcAddress(hDbg, "MiniDumpWriteDump") : NULL;
		if(!s_pfnWrite)
		{
			_snprintf_s(s_szLine, _countof(s_szLine), _TRUNCATE, "crash dump filter NOT installed: %s (error %lu)",
			            hDbg ? "dbghelp.dll has no MiniDumpWriteDump" : "dbghelp.dll cannot be loaded", GetLastError());
			return s_szLine;
		}
	}
	wchar_t wszPrefix[MAX_PATH * 2];
	_snwprintf_s(wszPrefix, _countof(wszPrefix), _TRUNCATE, L"%ls\\server-%lu-", wszDir, GetCurrentProcessId());
	wcscpy_s(s_wszPrefix, _countof(s_wszPrefix), wszPrefix);
	const bool bFirst = InterlockedExchange(&s_lInstalled, 1) == 0;
	if(bFirst)
		s_pfnPrevious = SetUnhandledExceptionFilter(Filter);	// once: a second install never chains to itself
	_snprintf_s(s_szLine, _countof(s_szLine), _TRUNCATE, "crash dump filter %s: %s\\server-%lu-<yyyymmdd-hhmmss>.dmp "
	            "(MiniDumpNormal + thread info + unloaded modules; dbghelp from System32)%s",
	            bFirst ? "installed" : "already installed, folder replaced", szRunDir, GetCurrentProcessId(),
	            bFirst && s_pfnPrevious ? "; the previous filter is called after the dump" : "");
	return s_szLine;
}

const wchar_t* SrvCrashDumpWritten() { return s_wszWritten; }

#ifdef SRV_CRASHDUMP_TEST
void SrvCrashDumpTestFailWrite(bool bFail) { s_bTestFailWrite = bFail; }
#endif

// ==================================================================================================================
// vp64 patch: the abort / terminate report (see srv_crashdump.h).
namespace
{
	volatile LONG s_lAbortEntered = 0;
	wchar_t s_wszAbortPrefix[MAX_PATH * 2] = L"";	// <runDir>\abort-

	void WriteAbortReport(const char* szKind, const char* szWhat, const void* pAddr)
	{
		if(InterlockedExchange(&s_lAbortEntered, 1) != 0)
			return;
		char szPath[MAX_PATH * 3];
		_snprintf_s(szPath, _countof(szPath), _TRUNCATE, "%ls%lu.txt", s_wszAbortPrefix, GetCurrentProcessId());
		FILE* f = fopen(szPath, "w");
		if(!f)
			return;
		fprintf(f, "server.exe abort report (vp64 patch)\n");
		fprintf(f, "kind: %s\n", szKind ? szKind : "?");
		fprintf(f, "what: %s\n", szWhat ? szWhat : "");
		if(pAddr)
		{
			HMODULE hModA = NULL;
			char szModA[MAX_PATH] = "?";
			if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			                      (LPCWSTR)pAddr, &hModA) && hModA)
			{
				wchar_t wszA[MAX_PATH];
				if(GetModuleFileNameW(hModA, wszA, MAX_PATH))
				{
					WideCharToMultiByte(CP_ACP, 0, wszA, -1, szModA, sizeof(szModA), NULL, NULL);
					const char* pA = strrchr(szModA, '\\');
					if(pA)
						memmove(szModA, pA + 1, strlen(pA + 1) + 1);
				}
			}
			fprintf(f, "at: %s+0x%llx\n", szModA,
			        (unsigned long long)(hModA ? (size_t)((const char*)pAddr - (const char*)(const void*)hModA) : (size_t)pAddr));
		}
		fprintf(f, "note: the frames below are module+offset; symbolize with the build's PDB"
		        " (llvm-symbolizer --obj=<dll> --relative-address 0x<offset>)\n");
		void* frames[64];
		const USHORT n = CaptureStackBackTrace(0, (DWORD)_countof(frames), frames, NULL);
		for(USHORT i = 0; i < n; ++i)
		{
			HMODULE hMod = NULL;
			char szMod[MAX_PATH] = "?";
			if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			                      (LPCWSTR)frames[i], &hMod) && hMod)
			{
				wchar_t wsz[MAX_PATH];
				if(GetModuleFileNameW(hMod, wsz, MAX_PATH))
				{
					WideCharToMultiByte(CP_ACP, 0, wsz, -1, szMod, sizeof(szMod), NULL, NULL);
					const char* p = strrchr(szMod, '\\');
					if(p)
						memmove(szMod, p + 1, strlen(p + 1) + 1);
				}
			}
			fprintf(f, "#%02u %s+0x%llx\n", (unsigned)i, szMod,
			        (unsigned long long)(hMod ? (size_t)((char*)frames[i] - (char*)(void*)hMod) : (size_t)frames[i]));
		}
		fflush(f);
		fclose(f);
	}

	void OnTerminate()
	{
		std::string text = "(terminate called without an active exception)";
		try
		{
			if(std::current_exception())
				std::rethrow_exception(std::current_exception());
		}
		catch(const std::exception& e)
		{
			text = std::string("std::exception: ") + e.what();
		}
		catch(...)
		{
			text = "an exception that is not a std::exception";
		}
		WriteAbortReport("std::terminate (an exception nothing caught)", text.c_str());
		TerminateProcess(GetCurrentProcess(), 3);
	}

	void OnAbort(int)
	{
		WriteAbortReport("abort() (SIGABRT)", "");
		TerminateProcess(GetCurrentProcess(), 3);
	}

	void OnInvalidParameter(const wchar_t* wszExpression, const wchar_t* wszFunction, const wchar_t* wszFile,
	                        unsigned int uLine, uintptr_t)
	{
		char szExpr[512] = "", szFunc[256] = "", szFile[512] = "";
		if(wszExpression)
			WideCharToMultiByte(CP_ACP, 0, wszExpression, -1, szExpr, sizeof(szExpr), NULL, NULL);
		if(wszFunction)
			WideCharToMultiByte(CP_ACP, 0, wszFunction, -1, szFunc, sizeof(szFunc), NULL, NULL);
		if(wszFile)
			WideCharToMultiByte(CP_ACP, 0, wszFile, -1, szFile, sizeof(szFile), NULL, NULL);
		char szWhy[1400];
		_snprintf_s(szWhy, _countof(szWhy), _TRUNCATE, "%s (expression %s) in %s line %u", szFunc, szExpr, szFile, uLine);
		WriteAbortReport("the CRT's invalid parameter handler", szWhy);
		// vp64 patch: also leave a minidump; the text report's frames are only module+offset.
		CONTEXT ctx;
		RtlCaptureContext(&ctx);
		EXCEPTION_RECORD rec;
		memset(&rec, 0, sizeof(rec));
		rec.ExceptionCode = 0xC0000409;  // STATUS_STACK_BUFFER_OVERRUN: what the CRT's abort raises
		void* aFrames[1];
		if(CaptureStackBackTrace(2, 1, aFrames, NULL) > 0)
			rec.ExceptionAddress = aFrames[0];
		EXCEPTION_POINTERS ep;
		ep.ExceptionRecord = &rec;
		ep.ContextRecord = &ctx;
		WriteMiniDump(&ep);
		TerminateProcess(GetCurrentProcess(), 3);
	}

	void OnPurecall()
	{
		WriteAbortReport("a pure virtual call", "");
		TerminateProcess(GetCurrentProcess(), 3);
	}
}  // namespace


namespace
{
	volatile LONG s_lThrowSeen = 0;
	wchar_t s_wszThrowPrefix[MAX_PATH * 2] = L"";

	void WriteThrowReport()
	{
		const LONG n = InterlockedIncrement(&s_lThrowSeen);
		if(n > 10)
			return;
		char szPath[MAX_PATH * 3];
		_snprintf_s(szPath, _countof(szPath), _TRUNCATE, "%ls%lu-%ld.txt", s_wszThrowPrefix, GetCurrentProcessId(), n);
		FILE* f = fopen(szPath, "w");
		if(!f)
			return;
		fprintf(f, "server.exe C++ throw report (vp64 patch)\n");
		fprintf(f, "what: a C++ exception (0xE06D7363) was thrown; the stack is the throw site\n");
		fprintf(f, "tick: %lu\n", GetTickCount());
		fprintf(f, "note: the frames below are module+offset; symbolize with the build's PDB\n");
		void* frames[64];
		const USHORT c = CaptureStackBackTrace(0, (DWORD)_countof(frames), frames, NULL);
		for(USHORT i = 0; i < c; ++i)
		{
			HMODULE hMod = NULL;
			char szMod[MAX_PATH] = "?";
			if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			                      (LPCWSTR)frames[i], &hMod) && hMod)
			{
				wchar_t wsz[MAX_PATH];
				if(GetModuleFileNameW(hMod, wsz, MAX_PATH))
				{
					WideCharToMultiByte(CP_ACP, 0, wsz, -1, szMod, sizeof(szMod), NULL, NULL);
					const char* p = strrchr(szMod, '\\');
					if(p)
						memmove(szMod, p + 1, strlen(p + 1) + 1);
				}
			}
			fprintf(f, "#%02u %s+0x%llx\n", (unsigned)i, szMod,
			        (unsigned long long)(hMod ? (size_t)((char*)frames[i] - (char*)(void*)hMod) : (size_t)frames[i]));
		}
		fflush(f);
		fclose(f);
	}

	LONG CALLBACK OnCppThrow(EXCEPTION_POINTERS* p)
	{
		if(p && p->ExceptionRecord && p->ExceptionRecord->ExceptionCode == 0xE06D7363 && s_lThrowSeen < 10)
			WriteThrowReport();
		if(p && p->ExceptionRecord && p->ExceptionRecord->ExceptionCode == 0x80000003)
		{
			WriteAbortReport("a breakpoint (int3: /GS or invalid_parameter)", "", p->ExceptionRecord->ExceptionAddress);
			WriteMiniDump(p);
		}
		return EXCEPTION_CONTINUE_SEARCH;
	}
}  // namespace

const char* SrvCrashDumpInstallAbort(const char* szRunDir)
{
	static char s_szLine[MAX_PATH * 3 + 96];
	if(!szRunDir || !szRunDir[0])
	{
		strcpy_s(s_szLine, "abort report NOT installed: no run folder");
		return s_szLine;
	}
	wchar_t wszDir[MAX_PATH * 2];
	if(!MultiByteToWideChar(CP_ACP, 0, szRunDir, -1, wszDir, _countof(wszDir)))
	{
		strcpy_s(s_szLine, "abort report NOT installed: the run folder's name cannot be converted");
		return s_szLine;
	}
	size_t n = wcslen(wszDir);
	while(n > 0 && (wszDir[n - 1] == L'\\' || wszDir[n - 1] == L'/'))
		wszDir[--n] = 0;
	_snwprintf_s(s_wszAbortPrefix, _countof(s_wszAbortPrefix), _TRUNCATE, L"%ls\\abort-", wszDir);
	std::set_terminate(&OnTerminate);
	_set_invalid_parameter_handler(&OnInvalidParameter);
	_set_purecall_handler(&OnPurecall);
	signal(SIGABRT, &OnAbort);
	_snprintf_s(s_szLine, _countof(s_szLine), _TRUNCATE,
	            "abort report installed (vp64 patch): %s\\abort-<pid>.txt on abort(), std::terminate, a pure call or "
	            "the CRT's invalid parameter handler", szRunDir);
	return s_szLine;
}

const char* SrvCrashDumpInstallCppThrow(const char* szRunDir)
{
	static char s_szLine[MAX_PATH * 3 + 96];
	if(!szRunDir || !szRunDir[0])
	{
		strcpy_s(s_szLine, "cpp throw report NOT installed: no run folder");
		return s_szLine;
	}
	wchar_t wszDir[MAX_PATH * 2];
	if(!MultiByteToWideChar(CP_ACP, 0, szRunDir, -1, wszDir, _countof(wszDir)))
	{
		strcpy_s(s_szLine, "cpp throw report NOT installed: the run folder does not convert");
		return s_szLine;
	}
	_snwprintf_s(s_wszThrowPrefix, _countof(s_wszThrowPrefix), _TRUNCATE, L"%ls\\throw-", wszDir);
	AddVectoredExceptionHandler(1, OnCppThrow);
	_snprintf_s(s_szLine, _countof(s_szLine), _TRUNCATE,
	            "cpp throw report installed (vp64 patch): %ls<pid>-<n>.txt on an unhandled C++ throw (0xE06D7363)",
	            s_wszThrowPrefix);
	return s_szLine;
}
