// sync_send_standin.cpp - ticket 5438 (epic 5393 T7a): the EXE's side of the send half of the multiplayer sync checks,
// as a stand-in for test_sync_send.py. Hand-written; no EXE code (D83): what the EXE does is the knowledge base's
// description (research/03-dll-engine-boundary/sync-archives-multiplayer.md 3.2): the DLL calls the engine utility's
// send{Unit,Plot,City,Player}SyncCheck (x86 slots 84, 85, 86, 88; thiscall, the methods are not DLLCALL), and the EXE
// reads from the stream only its word at +0x14 (the inlined GetBuf) and the virtual GetEOF (+0x30), and from the
// call-stack vector its first and last element words (+4, +8), copying everything before it returns.
//
// The stand-in loads the BUILT proxy as the EXE does (DllGetGameContext boots the real server), hands the proxy a fake
// engine utility through SetDLLIFace (a raw vtable: QueryInterface answers `this` as the EXE's does, Destroy does
// nothing, the four sends record what they read, every other slot ends the process with exit code 9 and names its
// slot), then calls SetDLLIFace(NULL). In the DLL's SetDLLIFace(NULL) the server destroys the old engine utility, and
// there, with VP_SERVER_TEST_SYNC_SEND set (srv_remote_sync.cpp MaybeTest), it sends the test's sync checks through the
// path a real Sync* takes: the server's body, the crossing, the proxy's hook, the look-alikes, this vtable.
//
//   sync_send_standin.exe <proxy dll> <lua dir> <SetDLLIFace slot> <unit slot> <plot slot> <city slot> <player slot>
//
// Output: "standin: ..." lines; one "exe: send ..." line per call of a send, with every word the EXE reads, the stream's
// other words, GetEOF, an FNV-1a of the bytes and the vector's words and pairs. Exit code 0 after an orderly shutdown
// (SetDLLIFace(NULL) returned, FreeLibrary); 1 a stand-in failure before the calls; 9 an unexpected slot; otherwise the
// proxy's own end (3: the report route).
// SPDX-License-Identifier: GPL-3.0-or-later
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <utility>
#include <vector>

typedef void* (*GetCtxFn)();
typedef bool(__stdcall* SetDllIFaceFn)(void* self, void* p);

static int Fail(int code, const char* why)
{
	printf("standin: FAIL: %s\n", why);
	fflush(stdout);
	return code;
}

// ---- the fake engine utility ---------------------------------------------------------------------------------------
enum
{
	kSlots = 320
};
static void* g_vtable[kSlots];
static struct FakeEngine
{
	void** vtable;
	long refs;
	unsigned char pad[248];
} g_engine;
static int g_sends = 0;

static uint32_t Word(const void* p, unsigned off)
{
	uint32_t w;
	memcpy(&w, static_cast<const char*>(p) + off, 4);
	return w;
}

static uint32_t Fnv(const unsigned char* p, uint32_t n)
{
	uint32_t h = 2166136261u;
	for (uint32_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
	return h;
}

// GetEOF through the stream's vtable at +0x30, as the EXE calls it (thiscall: a __fastcall pointer with a dummy edx)
typedef unsigned int(__fastcall* GetEofFn)(void* self, void* edx);

static void Record(const char* kind, int player, int a, int b, void* stream, const void* vec)
{
	++g_sends;
	char line[2048];
	int n = sprintf_s(line, "exe: send %s player=%d a=%d b=%d", kind, player, a, b);
	if (!stream || !vec)
	{
		printf("%s stream=%p vec=%p MISSING\n", line, stream, vec);
		return;
	}
	n += sprintf_s(line + n, sizeof(line) - n, " words=");
	for (unsigned off = 0; off < 0x30; off += 4)
		n += sprintf_s(line + n, sizeof(line) - n, "%s%08X", off ? "," : "", Word(stream, off));
	const GetEofFn eof = reinterpret_cast<GetEofFn>((*reinterpret_cast<void***>(stream))[0x30 / 4]);
	const uint32_t size = eof(stream, 0);
	const unsigned char* buf = reinterpret_cast<const unsigned char*>((uintptr_t)Word(stream, 0x14));
	n += sprintf_s(line + n, sizeof(line) - n, " eof=%u fnv=%08X", size, buf && size ? Fnv(buf, size) : 0u);
	// the vector: the EXE reads its first and last element words (+4, +8) and copies the pairs (0x38 bytes each)
	n += sprintf_s(line + n, sizeof(line) - n, " vec=%08X,%08X,%08X,%08X", Word(vec, 0), Word(vec, 4), Word(vec, 8),
	               Word(vec, 12));
	// VC9 with the proxy's STL setting (_SECURE_SCL=0, _HAS_ITERATOR_DEBUGGING=0: test_sync_send.py builds this program
	// so): the layout the EXE reads (a vector of 16 bytes, its first and last element words at +4 and +8, elements of 0x38)
	typedef std::vector<std::pair<std::string, std::string> > Pairs;
	static_assert(sizeof(Pairs) == 16 && sizeof(std::pair<std::string, std::string>) == 0x38,
	              "the stand-in must be built with the proxy's STL setting");
	const Pairs& v = *static_cast<const Pairs*>(vec);
	n += sprintf_s(line + n, sizeof(line) - n, " pairs=%u pairsize=%u", (unsigned)v.size(),
	               (unsigned)sizeof(std::pair<std::string, std::string>));
	for (size_t i = 0; i < v.size() && n < (int)sizeof(line) - 200; ++i)
		n += sprintf_s(line + n, sizeof(line) - n, " [%s|%s]", v[i].first.c_str(), v[i].second.c_str());
	printf("%s\n", line);
	fflush(stdout);
}

// The four sends (thiscall; `this` in ecx, the callee pops its stack arguments: __fastcall with a dummy edx).
static void __fastcall SendUnit(void* self, void*, int player, int unitId, void* stream, const void* vec)
{
	(void)self;
	Record("unit", player, unitId, 0, stream, vec);
}
static void __fastcall SendPlot(void* self, void*, int player, int x, int y, void* stream, const void* vec)
{
	(void)self;
	Record("plot", player, (short)x, (short)y, stream, vec);
}
static void __fastcall SendCity(void* self, void*, int player, int cityId, void* stream, const void* vec)
{
	(void)self;
	Record("city", player, cityId, 0, stream, vec);
}
static void __fastcall SendPlayer(void* self, void*, int player, void* stream, const void* vec)
{
	(void)self;
	Record("player", player, 0, 0, stream, vec);
}

// ICvUnknown (DLLCALL = __stdcall): QueryInterface(GUID by value) answers `this` (the EXE's engine utility does,
// proxy_rt.cpp ticket 5108's note); Destroy does nothing (the EXE's only counts down).
static void* __stdcall QueryInterface(void* self, GUID g)
{
	(void)g;
	++g_engine.refs;
	return self;
}
static void __stdcall Destroy(void* self)
{
	(void)self;
	--g_engine.refs;
}

// Every other slot: named, then the end (the arguments are unknown, so never return into the caller).
template <int N> struct Unexpected
{
	static void __stdcall Call(void*)
	{
		printf("standin: FAIL: the engine utility's slot %d was called (the test expects only QueryInterface, Destroy and "
		       "the four sends)\n", N);
		fflush(stdout);
		ExitProcess(9);
	}
};
template <int N> struct Fill
{
	static void Do()
	{
		g_vtable[N] = reinterpret_cast<void*>(&Unexpected<N>::Call);
		Fill<N - 1>::Do();
	}
};
template <> struct Fill<-1>
{
	static void Do() {}
};

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 8)
		return Fail(1, "usage: sync_send_standin.exe <proxy dll> <lua dir> <SetDLLIFace slot> <unit slot> <plot slot> "
		               "<city slot> <player slot>");
	const char* dll = argv[1];
	SetDllDirectoryA(argv[2]);   // lua51_Win32.dll, which the proxy imports
	const int setSlot = atoi(argv[3]);
	const int su = atoi(argv[4]), sp = atoi(argv[5]), sc = atoi(argv[6]), sy = atoi(argv[7]);
	if (setSlot <= 1 || su < 2 || sp < 2 || sc < 2 || sy < 2 || su >= kSlots || sp >= kSlots || sc >= kSlots || sy >= kSlots)
		return Fail(1, "bad slots");
	Fill<kSlots - 1>::Do();
	g_vtable[0] = reinterpret_cast<void*>(&QueryInterface);
	g_vtable[1] = reinterpret_cast<void*>(&Destroy);
	g_vtable[su] = reinterpret_cast<void*>(&SendUnit);
	g_vtable[sp] = reinterpret_cast<void*>(&SendPlot);
	g_vtable[sc] = reinterpret_cast<void*>(&SendCity);
	g_vtable[sy] = reinterpret_cast<void*>(&SendPlayer);
	g_engine.vtable = g_vtable;
	g_engine.refs = 1;

	HMODULE h = LoadLibraryA(dll);
	if (!h)
	{
		char m[96];
		sprintf_s(m, "LoadLibrary failed: error %u", (unsigned)GetLastError());
		return Fail(1, m);
	}
	{
		// the proxy's image range: the stream's vtable must be the proxy's own (D228: the EXE gets objects of the proxy)
		const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(h);
		const IMAGE_NT_HEADERS32* nt =
		    reinterpret_cast<const IMAGE_NT_HEADERS32*>(reinterpret_cast<const char*>(h) + dos->e_lfanew);
		printf("standin: proxy image %08X size %08X\n", (unsigned)(uintptr_t)h, (unsigned)nt->OptionalHeader.SizeOfImage);
	}
	GetCtxFn get = (GetCtxFn)GetProcAddress(h, "DllGetGameContext");
	if (!get) return Fail(1, "no DllGetGameContext export");
	void* ctx = get();
	printf("standin: DllGetGameContext -> %p\n", ctx);
	if (!ctx) return Fail(1, "DllGetGameContext returned NULL");
	SetDllIFaceFn s = (*reinterpret_cast<SetDllIFaceFn**>(ctx))[setSlot];
	printf("standin: SetDLLIFace(fake engine utility %p)\n", (void*)&g_engine);
	const bool r1 = s(ctx, &g_engine);
	printf("standin: SetDLLIFace(engine) -> %d\n", (int)r1);
	printf("standin: SetDLLIFace(NULL): the server sends the test's sync checks while the DLL destroys the old engine "
	       "utility\n");
	const bool r2 = s(ctx, NULL);
	printf("standin: SetDLLIFace(NULL) -> %d\n", (int)r2);
	FreeLibrary(h);
	printf("standin: done: %d send call(s)\n", g_sends);
	return 0;
}
