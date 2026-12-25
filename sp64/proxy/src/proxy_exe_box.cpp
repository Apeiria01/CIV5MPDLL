// proxy_exe_box.cpp - the EXE's modal boxes for the server's install waits (VP64 ticket 5109 (VP64), carried over).
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
// What and why: proxy_exe_box.h. Toolchain: clang-cl -m32, VC9 headers, C++03.
#include "proxy_exe_box.h"
#include "proxy_thread_stop.h"
#include "vp_exe_box.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace ProxyExeBox
{
// ---- the core -------------------------------------------------------------------------------------------------------
void Reset(Tracker& t, DWORD pid, DWORD mainTid, double msPerTick)
{
	(void)msPerTick;
	memset(&t, 0, sizeof(t));
	t.block.version = SP64SHELL_EXEBOX_VERSION;
	t.block.proxyPid = pid;
	t.block.mainTid = mainTid;
	t.block.everyMs = kEveryMs;
	t.block.method = SP64EXEBOX_METHOD_WINDOWS;
}

static void SetTitle(VPShellExeBox& b, const char* title)
{
	memset(b.title, 0, sizeof(b.title));
	if (!title) return;
	size_t n = strlen(title);
	if (n > sizeof(b.title) - 1)
	{
		n = sizeof(b.title) - 1;
		while (n > 0 && ((unsigned char)title[n] & 0xC0) == 0x80) n--;   // never half a UTF-8 letter
	}
	memcpy(b.title, title, n);
}

static void Close(Tracker& t, LONGLONG nowQpc, double msPerTick)
{
	const LONGLONG d = nowQpc > t.block.openQpc ? nowQpc - t.block.openQpc : 0;
	t.block.closedTicks += d;
	t.block.open = 0;
	t.block.openQpc = 0;
	t.block.lastCloseQpc = nowQpc;
	t.lastMs = (double)d * msPerTick;
	t.box = NULL;
}

static void Open(Tracker& t, HWND found, const char* title, LONGLONG nowQpc)
{
	t.box = found;
	t.block.open = 1;
	t.block.boxes++;
	t.block.openQpc = nowQpc > 0 ? nowQpc : 1;
	SetTitle(t.block, title);
}

int Check(Tracker& t, HWND found, const char* title, LONGLONG nowQpc, double msPerTick)
{
	t.block.watchQpc = nowQpc;
	if (found && !t.box)
	{
		Open(t, found, title, nowQpc);
		return kOpened;
	}
	if (!found && t.box)
	{
		Close(t, nowQpc, msPerTick);
		return kClosed;
	}
	if (found && found != t.box)
	{
		Close(t, nowQpc, msPerTick);
		Open(t, found, title, nowQpc);
		return kReplaced;
	}
	return kNone;
}

// ---- the product -----------------------------------------------------------------------------------------------
namespace
{
typedef int(WINAPI* InternalTextFn)(HWND, LPWSTR, int);

struct Watch
{
	ProxyThreadStop::Worker w;
	Tracker t;
	DWORD mainTid;
	DWORD everyMs;
	LineFn log;
	double msPerTick;
	InternalTextFn internalText;
	// the main section (product) or the test's block
	VPShellExeBox* testBlock;
	HANDLE map;
	VPShellHeader* hdr;
	wchar_t name[256];
	volatile LONG checks, writes, openFails;
	bool ran;
};
Watch g;

LONGLONG Qpc()
{
	LARGE_INTEGER q;
	QueryPerformanceCounter(&q);
	return q.QuadPart;
}

void Say(const char* fmt, ...)
{
	if (!g.log) return;
	char line[700];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf_s(line, sizeof(line), _TRUNCATE, fmt, ap);
	va_end(ap);
	g.log(line);
}

// UTF-8 of a window's text without a message (InternalGetWindowText); "" when it cannot be read.
void TextOf(HWND h, char* out, size_t cap)
{
	out[0] = 0;
	if (!h || !g.internalText) return;
	wchar_t w[256];
	const int n = g.internalText(h, w, 256);
	if (n <= 0) return;
	const int m = WideCharToMultiByte(CP_UTF8, 0, w, n < 255 ? n : 255, out, (int)cap - 1, NULL, NULL);
	out[m > 0 ? m : 0] = 0;
	for (char* p = out; *p; ++p)
		if (*p == '\r' || *p == '\n') *p = ' ';   // one log line
}

struct Find
{
	HWND found;
};

BOOL CALLBACK FindBox(HWND h, LPARAM lp)
{
	wchar_t cls[16];
	const int n = GetClassNameW(h, cls, 16);
	if (n == 6 && wcscmp(cls, L"#32770") == 0 && IsWindowVisible(h))
	{
		reinterpret_cast<Find*>(lp)->found = h;
		return FALSE;
	}
	return TRUE;
}

// The block to write: the test's, or the main section's (opened by name, again when the name changed); NULL: not open.
VPShellExeBox* Target()
{
	if (g.testBlock) return g.testBlock;
	wchar_t name[256];
	const DWORD n = GetEnvironmentVariableW(L"SP64SHELL_SECTION", name, 256);
	if (n == 0 || n >= 256) return NULL;
	if (g.hdr && wcscmp(name, g.name) == 0) return SP64SHELL_EXEBOX(g.hdr);
	if (g.hdr) UnmapViewOfFile(g.hdr);
	if (g.map) CloseHandle(g.map);
	g.hdr = NULL;
	g.map = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name);
	if (!g.map)
	{
		InterlockedIncrement(&g.openFails);
		return NULL;
	}
	g.hdr = (VPShellHeader*)MapViewOfFile(g.map, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, SP64SHELL_SECTION_BYTES);
	if (!g.hdr)
	{
		CloseHandle(g.map);
		g.map = NULL;
		InterlockedIncrement(&g.openFails);
		return NULL;
	}
	wcscpy_s(g.name, 256, name);
	return SP64SHELL_EXEBOX(g.hdr);
}

void Publish()
{
	VPShellExeBox* b = Target();
	if (!b) return;
	VpExeBoxWrite(b, g.t.block);
	InterlockedIncrement(&g.writes);
}

void Tick()
{
	InterlockedIncrement(&g.checks);
	Find f;
	f.found = NULL;
	EnumThreadWindows(g.mainTid, FindBox, reinterpret_cast<LPARAM>(&f));
	char title[SP64EXEBOX_TITLE_BYTES * 2];
	title[0] = 0;
	if (f.found && f.found != g.t.box) TextOf(f.found, title, sizeof(title));
	const int ev = Check(g.t, f.found, f.found && f.found != g.t.box ? title : NULL, Qpc(), g.msPerTick);
	Publish();
	if (ev == kClosed || ev == kReplaced)
		Say("exe box: box %u (\"%s\") of the EXE's main thread is gone after %.0f ms (as seen every %lu ms): the server's install "
		    "waits count again (%.0f ms of boxes in all; ticket 5109 (VP64))",
		    ev == kReplaced ? g.t.block.boxes - 1 : g.t.block.boxes, ev == kReplaced ? "(the one before)" : g.t.block.title, g.t.lastMs,
		    (unsigned long)g.everyMs, (double)g.t.block.closedTicks * g.msPerTick);
	if (ev == kOpened || ev == kReplaced)
	{
		char text[300];
		HWND st = GetDlgItem(f.found, 0xFFFF);   // a MessageBox's text (a static control of id -1)
		TextOf(st, text, sizeof(text));
		Say("exe box: the EXE's main thread (thread %lu) shows a box: window %p, title \"%s\", text \"%s\" (box %u): it stands in the "
		    "box until the player answers it; the server's install waits stand still meanwhile (ticket 5109 (VP64))",
		    (unsigned long)g.mainTid, f.found, g.t.block.title, text, g.t.block.boxes);
	}
}

DWORD WINAPI WatchThread(LPVOID)
{
	while (!ProxyThreadStop::StopAsked(g.w))
	{
		Tick();
		if (ProxyThreadStop::WaitStopOr(g.w, NULL, g.everyMs)) break;
	}
	ProxyThreadStop::Leave(g.w);
}

const char* StartWith(DWORD mainTid, LineFn log, VPShellExeBox* blk, DWORD everyMs)
{
	static char s_line[400];
	if (g.w.thread) return "exe box: the watch already runs";
	wchar_t v[16] = L"";
	if (!blk && GetEnvironmentVariableW(L"SP64EXEBOX_WATCH", v, 16) > 0 && v[0] == L'0')
		return "exe box: SP64EXEBOX_WATCH=0 (TEST ONLY): no watch of the EXE's boxes; the server's install waits count a box's time "
		       "(before ticket 5109 (VP64))";
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	g.msPerTick = 1000.0 / (double)f.QuadPart;
	g.mainTid = mainTid;
	g.everyMs = everyMs ? everyMs : kEveryMs;
	g.log = log;
	g.testBlock = blk;
	g.checks = g.writes = g.openFails = 0;
	Reset(g.t, GetCurrentProcessId(), mainTid, g.msPerTick);
	g.t.block.everyMs = g.everyMs;
	HMODULE u = GetModuleHandleW(L"user32.dll");
	g.internalText = u ? reinterpret_cast<InternalTextFn>(GetProcAddress(u, "InternalGetWindowText")) : NULL;
	if (!ProxyThreadStop::Start(g.w, WatchThread, NULL))
	{
		_snprintf_s(s_line, sizeof(s_line), _TRUNCATE,
		            "exe box: LOUD: the watch thread could not be created (error %lu): an EXE box during a load counts in the "
		            "server's install waits (ticket 5109 (VP64))",
		            (unsigned long)GetLastError());
		return s_line;
	}
	g.ran = true;
	_snprintf_s(s_line, sizeof(s_line), _TRUNCATE,
	            "exe box: watch thread %lu looks every %lu ms for a visible #32770 box of the EXE's main thread %lu (read only); its "
	            "time is published for the server's install waits (ticket 5109 (VP64))%s",
	            (unsigned long)g.w.tid, (unsigned long)g.everyMs, (unsigned long)mainTid,
	            g.internalText ? "" : " (no InternalGetWindowText: titles not read)");
	return s_line;
}

// After the thread stopped: a box still open is closed in the block (the watch can no longer see it end).
void FinalWrite()
{
	if (g.t.box) Check(g.t, NULL, NULL, Qpc(), g.msPerTick);
	else g.t.block.watchQpc = Qpc();
	Publish();
}

void Unmap()
{
	if (g.hdr) UnmapViewOfFile(g.hdr);
	if (g.map) CloseHandle(g.map);
	g.hdr = NULL;
	g.map = NULL;
	g.name[0] = 0;
}
}  // namespace

const char* Start(DWORD mainTid, LineFn log) { return StartWith(mainTid, log, NULL, kEveryMs); }

void StatusLine(char* out, size_t cap)
{
	if (!g.ran)
	{
		_snprintf_s(out, cap, _TRUNCATE, "exe box: no watch ran");
		return;
	}
	_snprintf_s(out, cap, _TRUNCATE,
	            "exe box: watch %s; %ld checks, %u box(es) of the EXE's main thread (%.0f ms closed in all%s), %ld block writes, %ld "
	            "section opens failed (ticket 5109 (VP64))",
	            g.w.thread ? "running" : "stopped", (long)g.checks, g.t.block.boxes, (double)g.t.block.closedTicks * g.msPerTick,
	            g.t.box ? ", one open" : "", (long)g.writes, (long)g.openFails);
}

void StopOrderly(char* line, size_t cap)
{
	line[0] = 0;
	if (!g.w.thread) return;
	DWORD ms = 0;
	const ProxyThreadStop::Result r = ProxyThreadStop::Stop(g.w, false, 2000, "exe box watch", g.log, &ms);
	FinalWrite();
	char st[400];
	StatusLine(st, sizeof(st));
	_snprintf_s(line, cap, _TRUNCATE, "%s; the watch thread stopped in order: %s (%lu ms)", st, ProxyThreadStop::ResultText(r),
	            (unsigned long)ms);
	Unmap();
}

bool OnUnload(char* line, size_t cap)
{
	if (!g.ran) return false;
	if (g.w.thread)
	{
		if (WaitForSingleObject(g.w.thread, 0) == WAIT_OBJECT_0)
			ProxyThreadStop::Close(g.w);   // ended already (the process's exit ends every thread before the detach)
		else
			ProxyThreadStop::Stop(g.w, true, 2000, "exe box watch", NULL, NULL);
		FinalWrite();
	}
	StatusLine(line, cap);
	Unmap();
	return true;
}

namespace Test
{
const char* StartAt(DWORD mainTid, LineFn log, VPShellExeBox* blk, DWORD everyMs) { return StartWith(mainTid, log, blk, everyMs); }
long Checks() { return g.checks; }
long Boxes() { return (long)g.t.block.boxes; }
double OpenMsTotal() { return (double)g.t.block.closedTicks * g.msPerTick; }
long Writes() { return g.writes; }
bool Running() { return g.w.thread != NULL; }
}  // namespace Test
}  // namespace ProxyExeBox
