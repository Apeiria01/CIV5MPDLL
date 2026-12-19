// sync_recv_standin.cpp - ticket 5439 (epic 5393 T7b): the EXE's side of the receive half of the multiplayer sync checks,
// as a stand-in for test_sync_recv.py. Hand-written; no EXE code (D83): the steps are the knowledge base's description of
// the EXE's behaviour (research/03-dll-engine-boundary/sync-archives-multiplayer.md 3.1 and 3.2): the receive handler
// calls the object's GetSyncArchive() (DLLCALL: __stdcall, `this` the first stack argument), then on the same thread
// runs its compiled compare: a count, then per entry an index, the archive's list (the word at +8) at that index with no
// bound check, the element's compare (+0x18, thiscall) on its read stream; after a difference each differing element's
// name (+0x20) and debugDump (+0x28, with the sender's call stacks: empty here), then a rewind and the apply: per entry
// the element's loadDelta (+0x08), a NULL element skipped. The read stream is an FMemoryStream of the EXE (FDataStream.h's
// virtual order) whose ReadIt and Skip throw a C++ exception past the end.
//
// The stand-in loads the BUILT proxy as the EXE does (DllGetGameContext boots the real server), hands the proxy a fake
// engine utility (QueryInterface answers `this`, Destroy does nothing, netMessageDebugLog records the line, every other
// slot ends the process with exit code 9 and names its slot), then a second one: in that SetDLLIFace the DLL destroys
// the first, and there, with VP_SERVER_TEST_SYNC_RECV=1, the server registers one stand-in object per kind and sends,
// through the first engine utility's netMessageDebugLog, their handles and each stand-in archive's recorded payload
// (srv_remote_sync.cpp MaybeTest). The stand-in then makes an object with the proxy's own wrapper vtable of each kind and
// that handle and runs the EXE's steps on what GetSyncArchive returns.
//
//   sync_recv_standin.exe <proxy dll> <lua dir> <SetDLLIFace slot> <netMessageDebugLog slot> <case>
//                         <city vtable rva> <city slot> <player vtable rva> <player slot> <plot vtable rva> <plot slot>
//                         <unit vtable rva> <unit slot>
//
// Cases: words, equal, differ, past, later, short, off, thread, slots, predict (test_sync_recv.py says what each shows).
// Output: "standin: ..." and "exe: ..." lines. Exit code 0 after an orderly shutdown (SetDLLIFace(NULL), FreeLibrary);
// 1 a stand-in failure before the EXE's steps; 7 a call returned that must not (a stop case); 8 the read stream threw (a
// read or skip past its end); 9 an unexpected slot of the engine utility; otherwise the proxy's own end (3).
// SPDX-License-Identifier: GPL-3.0-or-later
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

typedef void* (*GetCtxFn)();
typedef bool(__stdcall* SetDllIFaceFn)(void* self, void* p);
typedef void*(__stdcall* GetArchiveFn)(void* self);

static int Fail(int code, const char* why)
{
	printf("standin: FAIL: %s\n", why);
	fflush(stdout);
	return code;
}

static uint32_t Word(const void* p, unsigned off)
{
	uint32_t w;
	memcpy(&w, static_cast<const char*>(p) + off, 4);
	return w;
}

// ---- the fake engine utility (two objects, one vtable) --------------------------------------------------------------
enum
{
	kSlots = 320
};
static void* g_vtable[kSlots];
struct FakeEngine
{
	void** vtable;
	long refs;
	unsigned char pad[248];
};
static FakeEngine g_engine1, g_engine2;
static std::vector<std::string> g_netLog;

static void* __stdcall QueryInterface(void* self, GUID g)
{
	(void)g;
	++static_cast<FakeEngine*>(self)->refs;
	return self;
}
static void __stdcall Destroy(void* self) { --static_cast<FakeEngine*>(self)->refs; }
// netMessageDebugLog(const std::string&) const: thiscall (a __fastcall pointer with a dummy edx has its contract)
static void __fastcall NetLog(void* self, void*, const std::string* s)
{
	(void)self;
	g_netLog.push_back(s ? *s : std::string("(null)"));
	printf("exe: netMessageDebugLog %s\n", s ? s->c_str() : "(null)");
	fflush(stdout);
}
template <int N> struct Unexpected
{
	static void __stdcall Call(void*)
	{
		printf("standin: FAIL: the engine utility's slot %d was called (the test expects only QueryInterface, Destroy and "
		       "netMessageDebugLog)\n", N);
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

// ---- the EXE's read stream: FDataStream.h's virtual order (then FMemoryStream's Init, Uninit); throws past the end ----
class ExeStream
{
public:
	explicit ExeStream(const std::vector<char>& d) : m_d(d), m_pos(0) { memset(m_calls, 0, sizeof(m_calls)); }
	virtual ~ExeStream() {}
	virtual unsigned int ReadIt(unsigned int n, void* buf)
	{
		++m_calls[1];
		if (n > m_d.size() - m_pos) throw std::runtime_error("the EXE's ReadIt: read past the end");
		if (n) memcpy(buf, &m_d[m_pos], n);
		m_pos += n;
		return n;
	}
	virtual unsigned int WriteIt(unsigned int, const void*) { return Bad(2); }
	virtual void Skip(unsigned int n)
	{
		++m_calls[3];
		if (n > m_d.size() - m_pos) throw std::runtime_error("the EXE's Skip: skip past the end");
		m_pos += n;
	}
	virtual void Rewind()
	{
		++m_calls[4];
		m_pos = 0;
	}
	virtual bool AtEnd() const { return Bad(5) != 0; }
	virtual void FastFwd() { Bad(6); }
	virtual unsigned int GetBytesUsed() const { return Bad(7); }
	virtual unsigned int GetPosition() const
	{
		++m_calls[8];
		return m_pos;
	}
	virtual void SetPosition(unsigned int p)
	{
		++m_calls[9];
		Rewind();
		Skip(p);
	}
	virtual void Truncate() { Bad(10); }
	virtual void Flush() { Bad(11); }
	virtual unsigned int GetEOF() const
	{
		++m_calls[12];
		return (unsigned int)m_d.size();
	}
	virtual unsigned int GetSizeLeft() const
	{
		++m_calls[13];
		return (unsigned int)m_d.size() - m_pos;
	}
	virtual void CopyToMem(void*) { Bad(14); }
	virtual void RaiseException(std::exception& e) const
	{
		Bad(15);
		throw e;
	}
	virtual void Init(int, const void*, bool) { Bad(16); }
	virtual void Uninit() { Bad(17); }

	uint32_t U32()
	{
		uint32_t v;
		ReadIt(4, &v);
		return v;
	}
	std::vector<char> m_d;
	unsigned int m_pos;
	mutable long m_calls[18];
	mutable long m_bad;

private:
	unsigned int Bad(int slot) const
	{
		++m_calls[slot];
		printf("exe: LOUD: the read stream's slot +0x%02X was called (not expected)\n", slot * 4);
		return 0;
	}
};

// ---- the EXE's steps on the archive ---------------------------------------------------------------------------------
void** Vt(const void* o) { return *reinterpret_cast<void** const*>(o); }
template <class Fn> Fn Slot(const void* o, unsigned off) { return reinterpret_cast<Fn>(Vt(o)[off / 4]); }
typedef bool(__fastcall* CompareFn)(const void* self, void* edx, void* s);
typedef void(__fastcall* StreamFn)(void* self, void* edx, void* s);
typedef const std::string*(__fastcall* NameFn)(const void* self, void* edx);
typedef std::vector<std::pair<std::string, std::string> > CallStacks;
typedef std::string*(__fastcall* DumpFn)(const void* self, void* edx, std::string* ret, const CallStacks* cs);
typedef std::string*(__fastcall* StrFn)(const void* self, void* edx, std::string* ret);
typedef void(__fastcall* VoidFn)(void* self, void* edx);
typedef const std::string*(__fastcall* GetNameFn)(const void* self, void* edx, const void* var);
typedef void(__fastcall* SetNameFn)(const void* self, void* edx, const void* var, const std::string* name);
typedef std::string*(__fastcall* VarStrFn)(const void* self, void* edx, std::string* ret, const void* var);

void* const* ListOf(const void* archive) { return reinterpret_cast<void* const*>((uintptr_t)Word(archive, 8)); }

std::vector<const void*> ExeCompare(const void* archive, ExeStream& s, std::vector<uint32_t>* idx)
{
	std::vector<const void*> out;
	const uint32_t count = s.U32();
	for (uint32_t k = 0; k < count; ++k)
	{
		const uint32_t index = s.U32();
		const void* e = ListOf(archive)[index];   // no bound check, as the EXE
		if (!Slot<CompareFn>(e, 0x18)(e, NULL, &s))
		{
			out.push_back(e);
			if (idx) idx->push_back(index);
		}
	}
	return out;
}

void ExeApply(const void* archive, ExeStream& s)
{
	s.Rewind();
	const uint32_t count = s.U32();
	for (uint32_t k = 0; k < count; ++k)
	{
		const uint32_t index = s.U32();
		void* e = ListOf(archive)[index];
		if (e) Slot<StreamFn>(e, 0x08)(e, NULL, &s);
	}
}

// A std::string the proxy made (its heap is msvcr90's; this program is built with the static CRT, test_proxy_rt.py
// build): never freed here. The EXE shares the proxy's heap; this short-lived stand-in does not.
void LeakString(std::string*) {}

std::string Dump(const void* e)
{
	CallStacks cs;   // the sender's call stacks: empty from a release DLL
	union
	{
		char raw[sizeof(std::string)];
		double align;
	} u;
	std::string* r = Slot<DumpFn>(e, 0x28)(e, NULL, reinterpret_cast<std::string*>(u.raw), &cs);
	std::string t = r ? *r : std::string("(null)");
	LeakString(r);
	return t;
}

std::string Name(const void* e)
{
	const std::string* n = Slot<NameFn>(e, 0x20)(e, NULL);
	return n ? *n : std::string("(null)");
}

// ---- the objects the server registered ------------------------------------------------------------------------------
struct FakeWrapper   // proxy_ifaces.gen.h: class Proxy_<I> : public <I>, one member vpipc::Handle m_h
{
	void* vtable;
	unsigned long type;
	long id;
	unsigned char pad[248];
};
struct KindObj
{
	const char* name;
	unsigned long vtRva;
	int slot;
	unsigned long type;
	long id;
	std::vector<char> payload;   // the server's recorded payload of its stand-in archive (every variable)
	uint32_t n;
	FakeWrapper obj;
};
static KindObj g_kinds[4] = {{"city"}, {"player"}, {"plot"}, {"unit"}};
static HMODULE g_proxy;
static uint32_t g_imgBase, g_imgSize;

std::vector<char> Hex(const char* p, size_t n)
{
	std::vector<char> b;
	for (size_t i = 0; i + 2 <= n; i += 2)
	{
		char t[3] = {p[i], p[i + 1], 0};
		b.push_back((char)strtoul(t, NULL, 16));
	}
	return b;
}

// "VP64TEST sync-recv n=6 city=<type>:<id>:<hex> player=... plot=... unit=..."
bool ParseHandles()
{
	for (size_t i = 0; i < g_netLog.size(); ++i)
	{
		const std::string& l = g_netLog[i];
		if (l.compare(0, 18, "VP64TEST sync-recv") != 0) continue;
		const char* pn = strstr(l.c_str(), " n=");
		const uint32_t n = pn ? (uint32_t)strtoul(pn + 3, NULL, 10) : 0;
		int found = 0;
		for (int k = 0; k < 4; ++k)
		{
			std::string key = std::string(" ") + g_kinds[k].name + "=";
			const char* p = strstr(l.c_str(), key.c_str());
			if (!p) continue;
			p += key.size();
			char* e = NULL;
			g_kinds[k].type = strtoul(p, &e, 0);
			if (!e || *e != ':') continue;
			g_kinds[k].id = strtol(e + 1, &e, 10);
			if (!e || *e != ':') continue;
			const char* h = e + 1;
			size_t hl = strcspn(h, " ");
			g_kinds[k].payload = Hex(h, hl);
			g_kinds[k].n = n;
			++found;
		}
		return found == 4 && n > 0;
	}
	return false;
}

void* Archive(KindObj& k)
{
	k.obj.vtable = reinterpret_cast<char*>(g_proxy) + k.vtRva;
	k.obj.type = k.type;
	k.obj.id = k.id;
	GetArchiveFn fn = reinterpret_cast<GetArchiveFn>(reinterpret_cast<void**>(k.obj.vtable)[k.slot]);
	printf("standin: %s: calling GetSyncArchive (handle type 0x%lX id %ld)\n", k.name, k.type, k.id);
	void* a = fn(&k.obj);
	printf("standin: %s: GetSyncArchive returned %p\n", k.name, a);
	return a;
}

bool InImage(uint32_t p) { return p >= g_imgBase && p < g_imgBase + g_imgSize; }

// ---- the cases ------------------------------------------------------------------------------------------------------
void Words(KindObj& k)
{
	void* a = Archive(k);
	if (!a) return;
	printf("exe: %s words=", k.name);
	for (unsigned off = 0; off < 32; off += 4) printf("%s%08X", off ? "," : "", Word(a, off));
	printf("\n");
	void* const* l = ListOf(a);
	const uint32_t first = Word(a, 8), last = Word(a, 0x0C), end = Word(a, 0x10);
	const uint32_t n = (last - first) / 4, cap = (end - first) / 4;
	bool distinct = true, inImg = true, pad = true;
	for (uint32_t i = 0; i < n; ++i)
	{
		for (uint32_t j = 0; j < i; ++j) distinct &= l[i] != l[j];
		inImg &= l[i] != NULL && InImage(Word(l[i], 0));
	}
	const void* sentinel = cap > n ? l[n] : NULL;
	for (uint32_t i = n; i < cap; ++i) pad &= l[i] == sentinel;
	for (uint32_t i = 0; i < n; ++i) pad &= l[i] != sentinel;
	// VC9's empty std::set (the archive's +0x14): its head node (+0x18) links to itself, size (+0x1C) 0
	const uint32_t head = Word(a, 0x18), size = Word(a, 0x1C);
	const bool setOk = head != 0 && size == 0 && Word((void*)(uintptr_t)head, 0) == head &&
	                   Word((void*)(uintptr_t)head, 4) == head && Word((void*)(uintptr_t)head, 8) == head;
	printf("exe: %s list n=%u cap=%u distinct=%d elements-in-image=%d padding-all-sentinel=%d sentinel-in-image=%d "
	       "archive-vtable-in-image=%d set-empty=%d\n",
	       k.name, n, cap, (int)distinct, (int)inImg, (int)pad, sentinel ? (int)InImage(Word(sentinel, 0)) : 0,
	       (int)InImage(Word(a, 0)), (int)setOk);
	std::string names;
	for (uint32_t i = 0; i < n; ++i) names += (i ? "," : "") + Name(l[i]);
	printf("exe: %s names=%s\n", k.name, names.c_str());
	void* a2 = Archive(k);
	printf("exe: %s second-open-same=%d\n", k.name, (int)(a2 == a));
}

void Compare(KindObj& k, const std::vector<char>& payload, const char* label, bool apply)
{
	void* a = Archive(k);
	ExeStream s(payload);
	std::vector<uint32_t> idx;
	std::vector<const void*> mm = ExeCompare(a, s, &idx);
	printf("exe: %s %s compare mismatches=%u pos=%u size=%u sizeleft-calls=%ld reads=%ld skips=%ld setpos=%ld\n", k.name,
	       label, (unsigned)mm.size(), s.m_pos, (unsigned)s.m_d.size(), s.m_calls[13], s.m_calls[1], s.m_calls[3],
	       s.m_calls[9]);
	for (size_t i = 0; i < mm.size(); ++i)
		printf("exe: %s %s mismatch index=%u name=%s dump=[%s]\n", k.name, label, idx[i], Name(mm[i]).c_str(),
		       Dump(mm[i]).c_str());
	if (apply && !mm.empty())
	{
		ExeApply(a, s);
		printf("exe: %s %s apply pos=%u size=%u\n", k.name, label, s.m_pos, (unsigned)s.m_d.size());
	}
}

struct ThreadArg
{
	const void* e;
	ExeStream* s;
};
DWORD WINAPI OtherThread(void* p)
{
	ThreadArg* t = static_cast<ThreadArg*>(p);
	printf("standin: compare from another thread\n");
	const bool eq = Slot<CompareFn>(t->e, 0x18)(t->e, NULL, t->s);
	printf("standin: the compare from another thread returned %d\n", (int)eq);
	return 0;
}

void Slots(KindObj& k)
{
	void* a = Archive(k);
	void* e = ListOf(a)[1];
	ExeStream z(std::vector<char>(16, 0));
	union
	{
		char raw[sizeof(std::string)];
		double align;
	} u;
	for (int pass = 0; pass < 2; ++pass)
	{
		Slot<StreamFn>(e, 0x04)(e, NULL, &z);
		Slot<StreamFn>(e, 0x0C)(e, NULL, &z);
		Slot<StreamFn>(e, 0x10)(e, NULL, &z);
		Slot<VoidFn>(e, 0x14)(e, NULL);
		Slot<VoidFn>(e, 0x1C)(e, NULL);
		Slot<VoidFn>(e, 0x24)(e, NULL);
		std::string* r = Slot<StrFn>(e, 0x2C)(e, NULL, reinterpret_cast<std::string*>(u.raw));
		const bool ts = r && r->empty();
		LeakString(r);
		const bool gv = Slot<GetNameFn>(a, 0x04)(a, NULL, e) == NULL;
		std::string nm("x");
		Slot<SetNameFn>(a, 0x08)(a, NULL, e, &nm);
		r = Slot<VarStrFn>(a, 0x0C)(a, NULL, reinterpret_cast<std::string*>(u.raw), e);
		const bool dv = r && r->empty();
		LeakString(r);
		r = Slot<VarStrFn>(a, 0x10)(a, NULL, reinterpret_cast<std::string*>(u.raw), e);
		const bool st = r && r->empty();
		LeakString(r);
		printf("exe: slots pass %d toString-empty=%d getVariableName-null=%d debugDump-var-empty=%d "
		       "stackTraceRemark-empty=%d stream-untouched=%d\n",
		       pass, (int)ts, (int)gv, (int)dv, (int)st, (int)(z.m_pos == 0 && z.m_calls[1] == 0 && z.m_calls[3] == 0));
	}
}

int RunCase(const std::string& c)
{
	KindObj& city = g_kinds[0];
	const uint32_t n = city.n;
	if (c == "words")
	{
		for (int k = 0; k < 4; ++k) Words(g_kinds[k]);
		return 0;
	}
	if (c == "equal")
	{
		for (int k = 0; k < 4; ++k) Compare(g_kinds[k], g_kinds[k].payload, "recorded", true);
		return 0;
	}
	if (c == "differ")
	{
		// the recorded payload of the city with variable 0's value (an int at bytes 8..11) changed: one difference;
		// then the apply, then the same message again: equal
		std::vector<char> p = city.payload;
		p[8] ^= 0x5A;
		Compare(city, p, "differ", true);
		Compare(city, p, "again", true);
		Compare(city, city.payload, "back", true);
		return 0;
	}
	if (c == "past" || c == "later")
	{
		// the first entry's index (bytes 4..7) or the second's (12..15: after variable 0's 4 bytes) past N
		std::vector<char> p = city.payload;
		const uint32_t bad = n + (c == "past" ? 5u : 7u);
		memcpy(&p[c == "past" ? 4 : 12], &bad, 4);
		Compare(city, p, c.c_str(), true);
		return 7;
	}
	if (c == "short")
	{
		std::vector<char> p = city.payload;
		p.resize(p.size() - 2);
		Compare(city, p, "short", true);
		return 7;
	}
	if (c == "off")
	{
		Archive(city);
		return 7;
	}
	if (c == "thread")
	{
		void* a = Archive(city);
		ExeStream s(city.payload);
		s.U32();
		s.U32();
		ThreadArg t = {ListOf(a)[0], &s};
		HANDLE th = CreateThread(NULL, 0, OtherThread, &t, 0, NULL);
		WaitForSingleObject(th, 60000);
		CloseHandle(th);
		return 7;
	}
	if (c == "slots")
	{
		Slots(city);
		return 0;
	}
	if (c == "predict")
	{
		// the city's entries 0..5 (types int, vector, bool, int, vector, bool): for the second entry the EXE calls
		// element 4 (a vector too) instead of element 1: the prediction breaks, the fallback asks again from here
		void* a = Archive(city);
		ExeStream s(city.payload);
		const uint32_t count = s.U32();
		s.U32();
		const void* e0 = ListOf(a)[0];
		const bool eq0 = Slot<CompareFn>(e0, 0x18)(e0, NULL, &s);
		s.U32();
		const void* e4 = ListOf(a)[4];
		const bool eq4 = Slot<CompareFn>(e4, 0x18)(e4, NULL, &s);
		int rest = 0;
		for (uint32_t k = 2; k < count; ++k)
		{
			const uint32_t index = s.U32();
			const void* e = ListOf(a)[index];
			rest += Slot<CompareFn>(e, 0x18)(e, NULL, &s) ? 1 : 0;
		}
		printf("exe: city predict eq0=%d eq-element4-on-value1=%d rest-equal=%d of %u pos=%u size=%u\n", (int)eq0, (int)eq4,
		       rest, count - 2, s.m_pos, (unsigned)s.m_d.size());
		return 0;
	}
	printf("standin: FAIL: unknown case %s\n", c.c_str());
	return 1;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 14)
		return Fail(1, "usage: sync_recv_standin.exe <proxy dll> <lua dir> <SetDLLIFace slot> <netMessageDebugLog slot> "
		               "<case> <city vtable rva> <city slot> <player ...> <plot ...> <unit ...>");
	static_assert(sizeof(CallStacks) == 16 && sizeof(std::string) == 28,
	              "the stand-in must be built with the proxy's STL setting (VC9 layouts)");
	const char* dll = argv[1];
	SetDllDirectoryA(argv[2]);   // lua51_Win32.dll, which the proxy imports
	const int setSlot = atoi(argv[3]);
	const int logSlot = atoi(argv[4]);
	const std::string c = argv[5];
	for (int k = 0; k < 4; ++k)
	{
		g_kinds[k].vtRva = strtoul(argv[6 + 2 * k], NULL, 10);
		g_kinds[k].slot = atoi(argv[7 + 2 * k]);
		if (!g_kinds[k].vtRva || g_kinds[k].slot <= 1) return Fail(1, "bad vtable rva or slot");
	}
	if (setSlot <= 1 || logSlot < 2 || logSlot >= kSlots) return Fail(1, "bad slots");
	Fill<kSlots - 1>::Do();
	g_vtable[0] = reinterpret_cast<void*>(&QueryInterface);
	g_vtable[1] = reinterpret_cast<void*>(&Destroy);
	g_vtable[logSlot] = reinterpret_cast<void*>(&NetLog);
	g_engine1.vtable = g_engine2.vtable = g_vtable;
	g_engine1.refs = g_engine2.refs = 1;

	g_proxy = LoadLibraryA(dll);
	if (!g_proxy)
	{
		char m[96];
		sprintf_s(m, "LoadLibrary failed: error %u", (unsigned)GetLastError());
		return Fail(1, m);
	}
	{
		const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_proxy);
		const IMAGE_NT_HEADERS32* nt =
		    reinterpret_cast<const IMAGE_NT_HEADERS32*>(reinterpret_cast<const char*>(g_proxy) + dos->e_lfanew);
		g_imgBase = (uint32_t)(uintptr_t)g_proxy;
		g_imgSize = nt->OptionalHeader.SizeOfImage;
		printf("standin: proxy image %08X size %08X\n", g_imgBase, g_imgSize);
	}
	GetCtxFn get = (GetCtxFn)GetProcAddress(g_proxy, "DllGetGameContext");
	if (!get) return Fail(1, "no DllGetGameContext export");
	void* ctx = get();
	printf("standin: DllGetGameContext -> %p\n", ctx);
	if (!ctx) return Fail(1, "DllGetGameContext returned NULL");
	SetDllIFaceFn s = (*reinterpret_cast<SetDllIFaceFn**>(ctx))[setSlot];
	printf("standin: SetDLLIFace(engine 1) -> %d\n", (int)s(ctx, &g_engine1));
	printf("standin: SetDLLIFace(engine 2): the DLL destroys engine 1; the server's test trigger registers its objects\n");
	printf("standin: SetDLLIFace(engine 2) -> %d\n", (int)s(ctx, &g_engine2));
	if (!ParseHandles()) return Fail(1, "no complete VP64TEST sync-recv line from the server (VP_SERVER_TEST_SYNC_RECV=1?)");
	for (int k = 0; k < 4; ++k)
		printf("standin: %s handle type 0x%lX id %ld, recorded payload %u bytes, n=%u\n", g_kinds[k].name, g_kinds[k].type,
		       g_kinds[k].id, (unsigned)g_kinds[k].payload.size(), g_kinds[k].n);
	int rc = 1;
	try
	{
		rc = RunCase(c);
	}
	catch (const std::exception& e)
	{
		printf("standin: FAIL: the read stream threw: %s\n", e.what());
		fflush(stdout);
		ExitProcess(8);
	}
	if (rc == 7)
	{
		printf("standin: FAIL: case %s returned to the EXE where the game must have ended\n", c.c_str());
		return 7;
	}
	if (rc != 0) return rc;
	printf("standin: SetDLLIFace(NULL) -> %d\n", (int)s(ctx, NULL));
	FreeLibrary(g_proxy);
	printf("standin: done: case %s\n", c.c_str());
	return 0;
}
