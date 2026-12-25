// sync_recv_unit.cpp - offline test of the core of the receive half of the multiplayer sync checks (ticket 5439, epic 5393
// T7b, form A; research/07-architecture-decisions/design-2026-12-08-mp-real-sync-checks.md 3.1, 3.3, 9 item 3):
// proxy/src/proxy_sync_archive.cpp built with VP_SYNC_ARCHIVE_OFFLINE, so only the core is compiled (no proxy runtime, no
// DLL header): the archive and element look-alikes, the sentinel padding, the prediction cache and the wire. Nothing of
// the EXE is read (D83): the EXE's steps below are the knowledge base's description (research/03-dll-engine-boundary/
// sync-archives-multiplayer.md 3.1 and 3.2: read a count; per entry an index, the list at +8 at that index with no bound
// check, the element's compare at +0x18; after a difference debugDump +0x28 (and name +0x20), then a rewind and the
// apply: per entry the element's loadDelta at +0x08, a NULL element skipped; the read stream throws on a read or skip
// past its end).
//
// The server is a stand-in here (FakeServer: three value types, int 4 bytes, vector u32 count + 4 x count, bool 1 byte),
// reached through the core's Backend as the runtime glue reaches the real one; the stops throw TestStop.
//
//     sync_recv_unit.exe [--expect-fail] [-v]
//
// Built twice by test_sync_recv.py: with the proxy's toolchain (clang-cl -m32, the VC9 headers: FAutoArchive's 32 bytes
// and the vector's words are checked there) and with MSVC /fsanitize=address (x86). --expect-fail adds one deliberately
// wrong expectation (the program's own failure path: exit 1, one "FAIL line", the summary one short).
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#define VP_SYNC_ARCHIVE_OFFLINE 1
#include "proxy_sync_archive.h"
#include "vpipc/marshal.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ProxySyncArchive;

namespace
{
int g_checks = 0, g_failed = 0;
bool g_verbose = false;

void Check(bool ok, const char* what, long a = 0, long b = 0)
{
	++g_checks;
	if (!ok)
	{
		++g_failed;
		printf("FAIL line: %s (%ld, %ld)\n", what, a, b);
	}
	else if (g_verbose)
		printf("ok   %s\n", what);
}
void EQ(long a, long b, const char* what) { Check(a == b, what, a, b); }

uint32_t Word(const void* o, unsigned off)
{
	uint32_t w;
	memcpy(&w, static_cast<const char*>(o) + off, 4);
	return w;
}

// ---- the EXE's read stream: a stand-in with the EXE's behaviour (3.2: ReadIt and Skip throw past the end) ----------
struct ExeStream
{
	std::vector<char> data;
	uint32_t pos;
	long reads, skips, setPositions, sizeLefts;
	ExeStream() : pos(0), reads(0), skips(0), setPositions(0), sizeLefts(0) {}
	uint32_t SizeLeft() { ++sizeLefts; return (uint32_t)data.size() - pos; }
	void Read(uint32_t n, void* buf)
	{
		++reads;
		if (n > data.size() - pos) throw std::runtime_error("ExeStream::ReadIt: read past the end");
		if (n) memcpy(buf, &data[pos], n);
		pos += n;
	}
	void Skip(uint32_t n)
	{
		++skips;
		if (n > data.size() - pos) throw std::runtime_error("ExeStream::Skip: skip past the end");
		pos += n;
	}
	void SetPosition(uint32_t p)
	{
		++setPositions;   // the EXE's SetPosition is Rewind then Skip (3.2): it throws past the end the same way
		if (p > data.size()) throw std::runtime_error("ExeStream::SetPosition: past the end");
		pos = p;
	}
	uint32_t U32()
	{
		uint32_t v;
		Read(4, &v);
		return v;
	}
};
ExeStream* S(FDataStream* s) { return reinterpret_cast<ExeStream*>(s); }
FDataStream* F(ExeStream& s) { return reinterpret_cast<FDataStream*>(&s); }

uint32_t BSizeLeft(FDataStream* s) { return S(s)->SizeLeft(); }
uint32_t BPosition(FDataStream* s) { return S(s)->pos; }
void BRead(FDataStream* s, uint32_t n, void* buf) { S(s)->Read(n, buf); }
void BSetPosition(FDataStream* s, uint32_t p) { S(s)->SetPosition(p); }
void BSkip(FDataStream* s, uint32_t n) { S(s)->Skip(n); }

// ---- the stops ------------------------------------------------------------------------------------------------------
struct TestStop
{
	int which;   // 1 off, 2 sentinel, 3 generic
	Kind kind;
	std::string reason;
};
std::vector<std::string> g_log;
void BLog(const char* line)
{
	g_log.push_back(line);
	if (g_verbose) printf("     log: %s\n", line);
}
long LogCount(const char* needle)
{
	long n = 0;
	for (size_t i = 0; i < g_log.size(); ++i)
		if (g_log[i].find(needle) != std::string::npos) ++n;
	return n;
}
void BStopOff(Kind k, vpipc::Handle) { throw TestStop{1, k, "off"}; }
void BStopSentinel(Kind k, vpipc::Handle, const char* why) { throw TestStop{2, k, why ? why : ""}; }
void BStopGeneric(Kind k, vpipc::Handle, const char* why) { throw TestStop{3, k, why ? why : ""}; }

// ---- the server stand-in --------------------------------------------------------------------------------------------
struct FakeServer
{
	bool on;
	bool failInfo, failCall;
	int lie;   // 0 none; 1 wrong total; 2 a consumed past the payload; 3 a wrong first index
	std::string types;                  // per variable: 'i', 'v' or 'b'
	std::vector<std::string> values;    // the server's (local) value bytes per variable
	long infos, compares, applies;
	vpipc::Handle lastHandle;
	FakeServer() : on(true), failInfo(false), failCall(false), lie(0), infos(0), compares(0), applies(0)
	{
		lastHandle.type = 0;
		lastHandle.id = 0;
	}
	// Bytes of variable i's value at p (n bytes left); 0 = cut short
	uint32_t Size(uint32_t i, const char* p, uint32_t n) const
	{
		switch (types[i])
		{
		case 'i': return n >= 4 ? 4 : 0;
		case 'b': return n >= 1 ? 1 : 0;
		case 'v':
		{
			if (n < 4) return 0;
			uint32_t c;
			memcpy(&c, p, 4);
			if (c > (n - 4) / 4) return 0;
			return 4 + 4 * c;
		}
		}
		return 0;
	}
} g_srv;

bool BInfo(Kind, vpipc::Handle h, Info& out)
{
	++g_srv.infos;
	g_srv.lastHandle = h;
	if (g_srv.failInfo) return false;
	out = Info();
	out.status = g_srv.on ? kOk : kOff;
	if (g_srv.on)
		for (size_t i = 0; i < g_srv.types.size(); ++i)
		{
			char nm[64];
			sprintf_s(nm, "CvTest::m_var%u_%c", (unsigned)i, g_srv.types[i]);
			out.names.push_back(nm);
		}
	return true;
}

bool BCall(Kind, vpipc::Handle h, Op op, uint32_t first, const char* p, uint32_t n, Reply& out)
{
	g_srv.lastHandle = h;
	if (op == kOpCompare) ++g_srv.compares;
	if (op == kOpApply) ++g_srv.applies;
	if (g_srv.failCall) return false;
	out = Reply();
	const uint32_t nv = (uint32_t)g_srv.types.size();
	uint32_t pos = 0, idx = first;
	for (;;)
	{
		if (idx >= nv)
		{
			out = Reply();
			out.status = kDifferentList;
			out.badIndex = idx;
			out.n = nv;
			return true;
		}
		const uint32_t sz = g_srv.Size(idx, p + pos, n - pos);
		if (!sz) return false;   // the real server ends the game here (cut short): the call does not come back
		Entry e;
		e.index = idx;
		e.consumed = sz;
		if (op == kOpCompare)
		{
			e.equal = g_srv.values[idx] == std::string(p + pos, sz);
			if (!e.equal)
			{
				char t[64];
				sprintf_s(t, "Variable Out Of Sync : CvTest::m_var%u", (unsigned)idx);
				e.text = t;
			}
		}
		else
			g_srv.values[idx].assign(p + pos, sz);
		out.entries.push_back(e);
		pos += sz;
		if (pos == n) break;
		if (n - pos < 4) return false;
		memcpy(&idx, p + pos, 4);
		pos += 4;
	}
	if (g_srv.lie == 1) out.entries.back().consumed += 1;
	if (g_srv.lie == 2) out.entries[0].consumed = n + 8;
	if (g_srv.lie == 3) out.entries[0].index ^= 1;
	return true;
}

void Install()
{
	Backend b;
	b.sizeLeft = BSizeLeft;
	b.position = BPosition;
	b.read = BRead;
	b.setPosition = BSetPosition;
	b.skip = BSkip;
	b.info = BInfo;
	b.call = BCall;
	b.stopOff = BStopOff;
	b.stopSentinel = BStopSentinel;
	b.stopGeneric = BStopGeneric;
	b.log = BLog;
	SetBackend(b);
}

// A fresh process state with variables of these types; the server's values are a pattern per variable
void Fresh(const char* types)
{
	ResetForTest();
	g_srv = FakeServer();
	g_srv.types = types;
	for (size_t i = 0; i < g_srv.types.size(); ++i)
	{
		std::string v;
		uint32_t w = 1000u + (uint32_t)i * 7u;
		switch (g_srv.types[i])
		{
		case 'i': v.assign((const char*)&w, 4); break;
		case 'b': v.assign(1, (char)(i & 1)); break;
		case 'v':
		{
			const uint32_t c = (uint32_t)(i % 3);
			v.assign((const char*)&c, 4);
			for (uint32_t j = 0; j < c; ++j)
			{
				const uint32_t e = w + j;
				v.append((const char*)&e, 4);
			}
			break;
		}
		}
		g_srv.values.push_back(v);
	}
	g_log.clear();
}

vpipc::Handle H(uint32_t type, int32_t id)
{
	vpipc::Handle h;
	h.type = type;
	h.id = id;
	return h;
}

// A sync check payload: count, then (index, value) per entry; values from the server's, with overrides
std::vector<char> Payload(const std::vector<uint32_t>& idx, const std::vector<std::string>* over = NULL)
{
	std::vector<char> b(4);
	const uint32_t c = (uint32_t)idx.size();
	memcpy(&b[0], &c, 4);
	for (size_t k = 0; k < idx.size(); ++k)
	{
		const char* pi = (const char*)&idx[k];
		b.insert(b.end(), pi, pi + 4);
		const std::string& v = (over && k < over->size() && !(*over)[k].empty()) ? (*over)[k]
		                       : idx[k] < g_srv.values.size() ? g_srv.values[idx[k]] : std::string(4, '\x55');
		b.insert(b.end(), v.begin(), v.end());
	}
	return b;
}

// ---- the EXE's calls by vtable offset (thiscall: a __fastcall pointer with a dummy edx argument has its contract) ----
void** Vt(const void* o) { return *reinterpret_cast<void** const*>(o); }
template <class Fn> Fn Slot(const void* o, unsigned off) { return reinterpret_cast<Fn>(Vt(o)[off / 4]); }
typedef bool(__fastcall* CompareFn)(const void* self, void* edx, FDataStream* s);
typedef void(__fastcall* StreamFn)(void* self, void* edx, FDataStream* s);
typedef const std::string*(__fastcall* NameFn)(const void* self, void* edx);
typedef std::string*(__fastcall* DumpFn)(const void* self, void* edx, std::string* ret, const CallStacks* cs);
typedef std::string*(__fastcall* StrFn)(const void* self, void* edx, std::string* ret);
typedef void(__fastcall* VoidFn)(void* self, void* edx);
typedef const std::string*(__fastcall* GetNameFn)(const void* self, void* edx, const void* var);
typedef void(__fastcall* SetNameFn)(const void* self, void* edx, const void* var, const std::string* name);
typedef std::string*(__fastcall* VarStrFn)(const void* self, void* edx, std::string* ret, const void* var);

Element* const* ListOf(const Archive* a)
{
	return reinterpret_cast<Element* const*>(Word(a, 8));
}

// The EXE's compare (3.1): the mismatched elements, in order
std::vector<const Element*> ExeCompare(const Archive* a, ExeStream& s)
{
	std::vector<const Element*> out;
	const uint32_t count = s.U32();
	for (uint32_t k = 0; k < count; ++k)
	{
		const uint32_t index = s.U32();
		const Element* e = ListOf(a)[index];   // no bound check, as the EXE
		if (!Slot<CompareFn>(e, 0x18)(e, NULL, F(s))) out.push_back(e);
	}
	return out;
}

// The EXE's apply (3.2): rewind, count, per entry the element's loadDelta; a NULL element skipped
void ExeApply(const Archive* a, ExeStream& s)
{
	s.SetPosition(0);
	const uint32_t count = s.U32();
	for (uint32_t k = 0; k < count; ++k)
	{
		const uint32_t index = s.U32();
		Element* e = ListOf(a)[index];
		if (e) Slot<StreamFn>(e, 0x08)(e, NULL, F(s));
	}
}

std::string Dump(const Element* e)
{
	CallStacks cs;
	union
	{
		char raw[sizeof(std::string)];
		double align;
	} u;
	std::string* r = Slot<DumpFn>(e, 0x28)(e, NULL, reinterpret_cast<std::string*>(u.raw), &cs);
	std::string t = *r;
	r->~basic_string();
	return t;
}

// ---- 1. the wire ------------------------------------------------------------------------------------------------
void TestWire()
{
	uint8_t buf[512];
	vpipc::Writer w;
	w.reset(buf, sizeof(buf), false);
	EncodeRequest(w, kOpInfo, 0, NULL, 0);
	EQ(w.size(), 8, "wire: info request is u32 magic, u32 op");
	EQ(Word(w.data(), 0), (long)kMagic, "wire: info: the magic word first");
	EQ(Word(w.data(), 4), kOpInfo, "wire: info: the op");
	w.reset(buf, sizeof(buf), false);
	const char pay[5] = {1, 2, 3, 4, 5};
	EncodeRequest(w, kOpCompare, 17, pay, 5);
	EQ(Word(w.data(), 4), kOpCompare, "wire: compare: the op");
	EQ(Word(w.data(), 8), 17, "wire: compare: the first index");
	EQ(Word(w.data(), 12), 5, "wire: compare: the payload's length");
	Check(memcmp(w.data() + 16, pay, 5) == 0, "wire: compare: the payload's bytes");
	EQ(w.size(), 24, "wire: compare: 16 bytes of words, the payload padded to 4");
	w.reset(buf, sizeof(buf), false);
	EncodeRequest(w, kOpStop, 0, "why", 3);
	EQ(Word(w.data(), 4), kOpStop, "wire: stop: the op");
	vpipc::Reader rs;
	rs.reset(w.data() + 8, w.size() - 8);
	uint32_t ln = 0;
	const char* why = rs.cstr(&ln);
	Check(why && ln == 3 && strcmp(why, "why") == 0, "wire: stop: the reason as str");

	// answers
	w.reset(buf, sizeof(buf), false);
	w.u32(kOk);
	w.u32(2);
	w.str("CvCity::m_iA");
	w.str("CvCity::m_aiB");
	Info inf;
	vpipc::Reader r;
	r.reset(w.data(), w.size());
	Check(DecodeInfo(r, inf) && inf.status == kOk && inf.names.size() == 2 && inf.names[1] == "CvCity::m_aiB",
	      "wire: info answer decoded (status, N, names)");
	r.reset(w.data(), w.size() - 4);
	Check(!DecodeInfo(r, inf), "wire (negative): an info answer cut short is refused");
	w.reset(buf, sizeof(buf), false);
	w.u32(kOk);
	w.u32(kMaxVars + 1);
	r.reset(w.data(), w.size());
	Check(!DecodeInfo(r, inf), "wire (negative): an info answer over kMaxVars names is refused");
	w.reset(buf, sizeof(buf), false);
	w.u32(kOff);
	r.reset(w.data(), w.size());
	Check(DecodeInfo(r, inf) && inf.status == kOff && inf.names.empty(), "wire: info answer kOff (the switch off)");

	w.reset(buf, sizeof(buf), false);
	w.u32(kOk);
	w.u32(2);
	w.u32(3), w.u32(4), w.u32(1);
	w.u32(9), w.u32(1), w.u32(0), w.str("text of 9");
	Reply rp;
	r.reset(w.data(), w.size());
	Check(DecodeReply(kOpCompare, r, rp) && rp.status == kOk && rp.entries.size() == 2 && rp.entries[0].index == 3 &&
	          rp.entries[0].consumed == 4 && rp.entries[0].equal && rp.entries[1].index == 9 && !rp.entries[1].equal &&
	          rp.entries[1].text == "text of 9",
	      "wire: compare answer decoded (index, consumed, equal, the text of a differing variable)");
	w.u32(7);
	r.reset(w.data(), w.size());
	Check(!DecodeReply(kOpCompare, r, rp), "wire (negative): a compare answer with bytes left over is refused");
	w.reset(buf, sizeof(buf), false);
	w.u32(kOk);
	w.u32(1);
	w.u32(5), w.u32(8);
	r.reset(w.data(), w.size());
	Check(DecodeReply(kOpApply, r, rp) && rp.entries.size() == 1 && rp.entries[0].index == 5 && rp.entries[0].consumed == 8,
	      "wire: apply answer decoded (index, consumed)");
	w.reset(buf, sizeof(buf), false);
	w.u32(kDifferentList);
	w.u32(600), w.u32(345);
	r.reset(w.data(), w.size());
	Check(DecodeReply(kOpCompare, r, rp) && rp.status == kDifferentList && rp.badIndex == 600 && rp.n == 345 &&
	          rp.entries.empty(),
	      "wire: different-list answer decoded (the index, the server's N)");
	w.reset(buf, sizeof(buf), false);
	w.u32(kOk);
	w.u32(0x7FFFFFFF);
	r.reset(w.data(), w.size());
	Check(!DecodeReply(kOpApply, r, rp), "wire (negative): an answer whose count it does not carry is refused");

	// the consistency of an answer: 2 entries of 4 + 4 + 4 bytes = 12 bytes
	Reply ok;
	Entry e;
	e.index = 3, e.consumed = 4;
	ok.entries.push_back(e);
	e.index = 5;
	ok.entries.push_back(e);
	Check(CheckReply(ok, 3, 12, 10).empty(), "check: an answer that covers the payload exactly holds");
	Check(!CheckReply(ok, 3, 13, 10).empty(), "check (negative): an answer that covers less than the payload");
	Check(!CheckReply(ok, 4, 12, 10).empty(), "check (negative): a first index other than the element's");
	Check(!CheckReply(ok, 3, 12, 5).empty(), "check (negative): an index >= N");
	Reply none;
	Check(!CheckReply(none, 3, 12, 10).empty(), "check (negative): an answer without entries");
}

// ---- 2. the look-alikes' layout and the sentinel padding -----------------------------------------------------------
void TestLayout()
{
	Fresh("ivbiv");
	Archive* a = Open(kCity, H(0x10007, 8193));
	Check(a != NULL, "open: an archive for the city");
	EQ(g_srv.infos, 1, "open: one info round trip for the kind");
	EQ((long)g_srv.lastHandle.id, 8193, "open: the info asked with the object's handle");
#if defined(_M_IX86) && defined(_CPPLIB_VER) && _CPPLIB_VER == 505
	EQ(sizeof(Archive), 32, "layout: the archive is FAutoArchive's 32 bytes (VC9, x86)");
	EQ(sizeof(std::set<void*>), 12, "layout: the VC9 set is 12 bytes");
#endif
	EQ(VarCount(kCity), 5, "layout: N from the server");
	EQ((long)Word(a, 8), (long)(uintptr_t)Storage(kCity), "layout: the word at +8 is the list (the EXE reads it)");
	EQ((long)(Word(a, 0x0C) - Word(a, 8)), 5 * 4, "layout: the vector's last - first = N pointers");
	EQ((long)(Word(a, 0x10) - Word(a, 8)), (long)((5 + kPadding) * 4), "layout: end - first = N + P pointers");
	Element* const* l = ListOf(a);
	bool distinct = true, inRange = true;
	for (uint32_t i = 0; i < 5; ++i)
	{
		for (uint32_t j = 0; j < i; ++j) distinct &= l[i] != l[j];
		inRange &= l[i] != NULL && l[i] != Sentinel(kCity) && l[i]->m_index == (int32_t)i;
	}
	Check(distinct && inRange, "layout: entries 0..N-1 are N distinct elements, element i has index i");
	bool pad = true;
	for (uint32_t i = 5; i < 5 + kPadding; ++i) pad &= l[i] == Sentinel(kCity);
	Check(pad && Sentinel(kCity) != NULL && Sentinel(kCity)->m_index < 0,
	      "layout: entries N..N+P-1 all point to the kind's sentinel");
	Check(Vt(l[0]) == Vt(l[4]), "layout: one element class (one vtable)");
	Check(Vt(Sentinel(kCity)) != NULL, "layout: the sentinel has a vtable");
	Check(Word(a, 0) != 0, "layout: the archive has a vtable");
	// the names (name() +0x20)
	const std::string* nm = Slot<NameFn>(l[2], 0x20)(l[2], NULL);
	Check(nm && *nm == "CvTest::m_var2_b", "name (+0x20): element 2's name from the cached names");
	// the same archive again; another kind its own
	Archive* a2 = Open(kCity, H(0x10007, 8194));
	Check(a2 == a, "open: the same archive for a second city (one per kind)");
	EQ(g_srv.infos, 1, "open: no second info round trip for the kind");
	Archive* ap = Open(kPlayer, H(0x31, 1));
	Check(ap != a && Word(ap, 8) != Word(a, 8), "open: the player has its own archive and list");
	EQ(g_srv.infos, 2, "open: one info round trip for the second kind");
	EQ(GetStats().opens, 3, "stats: three opens");
}

// ---- 3. the switch off and failed infos -----------------------------------------------------------------------------
void TestOff()
{
	Fresh("ii");
	g_srv.on = false;
	int which = 0;
	try
	{
		Open(kUnit, H(0x41, 16385));
	}
	catch (const TestStop& t)
	{
		which = t.which;
	}
	EQ(which, 1, "off: the switch off ends the game as R2 does (stopOff)");
	EQ(VarCount(kUnit), 0, "off: no list made");
	Fresh("ii");
	g_srv.failInfo = true;
	which = 0;
	try
	{
		Open(kPlot, H(0x36, 3));
	}
	catch (const TestStop& t)
	{
		which = t.which;
	}
	EQ(which, 1, "off: a failed info call (an older server's loud default) ends the game as R2 does");
	Fresh("");
	which = 0;
	Archive* a = NULL;
	try
	{
		a = Open(kPlayer, H(0x31, 0));
	}
	catch (const TestStop& t)
	{
		which = t.which;
	}
	Check(a != NULL && which == 0 && VarCount(kPlayer) == 0,
	      "open: a server with an empty list (N = 0) gives an archive whose every entry is the sentinel");
	if (a)
	{
		which = 0;
		ExeStream s;
		s.data = Payload(std::vector<uint32_t>(1, 0));
		try
		{
			ExeCompare(a, s);
		}
		catch (const TestStop& t)
		{
			which = t.which;
		}
		EQ(which, 2, "open: with N = 0 the first compare reaches the sentinel's stop");
	}
}

// ---- 4. compare: equal, differing, the apply -------------------------------------------------------------------------
void TestCompare()
{
	Fresh("ivbivi");
	Archive* a = Open(kCity, H(0x10007, 8193));
	const uint32_t all[] = {0, 1, 2, 3, 4, 5};
	ExeStream s;
	s.data = Payload(std::vector<uint32_t>(all, all + 6));
	std::vector<const Element*> mm = ExeCompare(a, s);
	EQ((long)mm.size(), 0, "equal: no mismatched variable");
	EQ(g_srv.compares, 1, "equal: one compare round trip for the message");
	EQ((long)s.pos, (long)s.data.size(), "equal: the EXE's stream is read to its end");
	EQ(GetStats().answered, 6, "equal: six element calls answered");
	EQ(GetStats().broken, 0, "equal: no broken prediction");
	EQ(s.setPositions, 1, "equal: the stream's position was set back once (after the one read of the rest)");
	EQ(s.reads, 8, "equal: the EXE's own reads (count, 6 indexes) and the proxy's one read of the rest");

	// a subset message in another order, one value differing
	Archive* b = Open(kCity, H(0x10007, 77));
	Check(b == a, "differ: the same archive for the next message");
	const uint32_t sub[] = {4, 1, 3};
	std::vector<std::string> over(3);
	{
		const uint32_t c = 2, e0 = 5, e1 = 6;
		over[1].assign((const char*)&c, 4);
		over[1].append((const char*)&e0, 4);
		over[1].append((const char*)&e1, 4);
	}
	ExeStream d;
	d.data = Payload(std::vector<uint32_t>(sub, sub + 3), &over);
	mm = ExeCompare(a, d);
	Check(mm.size() == 1 && mm[0] == ListOf(a)[1], "differ: exactly the differing variable (index 1) is mismatched");
	EQ(g_srv.compares, 2, "differ: one compare round trip for the second message");
	EQ((long)d.pos, (long)d.data.size(), "differ: the stream read to its end");
	if (mm.size() == 1)
	{
		Check(Dump(mm[0]) == "Variable Out Of Sync : CvTest::m_var1", "differ: debugDump (+0x28) is the server's text");
		const std::string* nm = Slot<NameFn>(mm[0], 0x20)(mm[0], NULL);
		Check(nm && *nm == "CvTest::m_var1_v", "differ: name (+0x20) of the mismatched variable");
	}
	// the apply over every entry
	ExeApply(a, d);
	EQ(g_srv.applies, 1, "apply: one apply round trip for the message");
	EQ((long)d.pos, (long)d.data.size(), "apply: the stream read to its end");
	Check(g_srv.values[1] == over[1], "apply: the server took the sender's value of the differing variable");
	// the next message with the sender's values: equal now
	Open(kCity, H(0x10007, 77));
	ExeStream e;
	e.data = Payload(std::vector<uint32_t>(sub, sub + 3), &over);
	mm = ExeCompare(a, e);
	EQ((long)mm.size(), 0, "apply: the same message compares equal after the apply");
	EQ(GetStats().broken, 0, "compare: no broken prediction in these messages");
	// debugDump of an element that was equal: "" with a LOUD line
	const long loud = LogCount("LOUD");
	Check(Dump(ListOf(a)[0]).empty() && LogCount("LOUD") == loud + 1,
	      "debugDump of a variable that was not reported different: empty, one LOUD line");
}

// ---- 5. the sentinel, the different list, the refusals ---------------------------------------------------------------
int Run(Archive* a, ExeStream& s, std::string* why = NULL)
{
	try
	{
		ExeCompare(a, s);
	}
	catch (const TestStop& t)
	{
		if (why) *why = t.reason;
		return t.which;
	}
	catch (const std::exception&)
	{
		return 9;   // the EXE's stream threw: a read past its end
	}
	return 0;
}

void TestStops()
{
	Fresh("iii");
	Archive* a = Open(kUnit, H(0x42, 16385));
	// the first entry's index past N: the EXE calls the sentinel itself
	ExeStream s;
	s.data = Payload(std::vector<uint32_t>(1, 3 + 100));
	std::string why;
	EQ(Run(a, s, &why), 2, "past N: an index in the padding reaches the sentinel: R2's stop");
	Check(why.find("103") != std::string::npos && why.find("3 variables") != std::string::npos,
	      "past N: the reason names the index and this build's count");
	EQ(g_srv.compares, 0, "past N: no compare round trip (the sentinel answers)");
	// a later entry past N: the server's different-list answer, at the first element call
	Open(kUnit, H(0x42, 16385));
	const uint32_t idx[] = {0, 7};
	ExeStream t;
	t.data = Payload(std::vector<uint32_t>(idx, idx + 2));
	why.clear();
	EQ(Run(a, t, &why), 2, "different list: a later index >= N ends the game with R2's message at the first element call");
	EQ((long)t.pos, 8, "different list: nothing skipped on the EXE's stream (it stands after the first index)");
	Check(why.find("7") != std::string::npos, "different list: the reason names the index");
	// the sentinel's other slots stop too
	const Element* sen = Sentinel(kUnit);
	int which = 0;
	try
	{
		Slot<NameFn>(sen, 0x20)(sen, NULL);
	}
	catch (const TestStop& x)
	{
		which = x.which;
	}
	EQ(which, 2, "sentinel: name() stops (R2's message)");
	which = 0;
	try
	{
		ExeStream u;
		u.data = Payload(std::vector<uint32_t>(1, 0));
		u.pos = 8;
		Slot<StreamFn>(const_cast<Element*>(sen), 0x08)(const_cast<Element*>(sen), NULL, F(u));
	}
	catch (const TestStop& x)
	{
		which = x.which;
	}
	EQ(which, 2, "sentinel: loadDelta stops (the apply indexes the list with no bound too)");
	// a payload cut short: the server does not answer (the real one ends the game itself); the proxy's generic stop
	Fresh("iii");
	a = Open(kUnit, H(0x42, 9));
	const uint32_t i3[] = {0, 1, 2};
	ExeStream c;
	c.data = Payload(std::vector<uint32_t>(i3, i3 + 3));
	c.data.resize(c.data.size() - 2);
	which = Run(a, c, &why);
	EQ(which, 3, "cut short: the server refuses; the generic stop (never a read past the end)");
	// an answer that does not cover the payload exactly; a consumed past the payload; a wrong first index
	for (int lie = 1; lie <= 3; ++lie)
	{
		Fresh("iii");
		g_srv.lie = lie;
		a = Open(kUnit, H(0x42, 9));
		ExeStream l;
		l.data = Payload(std::vector<uint32_t>(i3, i3 + 3));
		const uint32_t skips = 0;
		which = Run(a, l, &why);
		Check(which == 3 && l.skips == (long)skips, lie == 1   ? "inconsistent answer (total): generic stop, nothing skipped"
		                                           : lie == 2 ? "inconsistent answer (consumed past the payload): generic stop, "
		                                                         "never a skip past the end"
		                                                      : "inconsistent answer (first index): generic stop",
		      which, l.skips);
	}
	// a failed call
	Fresh("iii");
	g_srv.failCall = true;
	a = Open(kUnit, H(0x42, 9));
	ExeStream f;
	f.data = Payload(std::vector<uint32_t>(i3, i3 + 3));
	EQ(Run(a, f, &why), 3, "failed call: the generic stop");
	// a payload over the limit: no call at all
	Fresh("v");
	a = Open(kUnit, H(0x42, 9));
	ExeStream big;
	std::vector<std::string> ov(1);
	const uint32_t cnt = kMaxBytes / 4;
	ov[0].assign((const char*)&cnt, 4);
	ov[0].append(cnt * 4, '\0');
	big.data = Payload(std::vector<uint32_t>(1, 0), &ov);
	EQ(Run(a, big, &why), 3, "over 1 MiB: the generic stop");
	EQ(g_srv.compares, 0, "over 1 MiB: no compare round trip");
}

// ---- 6. a broken prediction ---------------------------------------------------------------------------------------
void TestBroken()
{
	Fresh("iiii");
	Archive* a = Open(kCity, H(0x10007, 1));
	const uint32_t idx[] = {0, 1, 2};
	ExeStream s;
	s.data = Payload(std::vector<uint32_t>(idx, idx + 3));
	// an EXE that, for the second entry, calls element 3 (the same type) instead of element 1
	s.U32();
	s.U32();
	const Element* e0 = ListOf(a)[0];
	const bool eq0 = Slot<CompareFn>(e0, 0x18)(e0, NULL, F(s));
	s.U32();
	const Element* e3 = ListOf(a)[3];
	bool eq3 = false;
	int which = 0;
	try
	{
		eq3 = Slot<CompareFn>(e3, 0x18)(e3, NULL, F(s));
	}
	catch (const TestStop& t)
	{
		which = t.which;
	}
	Check(eq0 && which == 0, "broken: the first entry answered from the answer", which);
	EQ(GetStats().broken, 1, "broken: the unexpected index dropped the cache (one broken prediction)");
	EQ(g_srv.compares, 2, "broken: the fallback asked again from the current position (a second round trip)");
	Check(LogCount("prediction") == 1, "broken: one LOUD line for it");
	Check(!eq3, "broken: element 3 compared against element 1's value: not equal (the server ran the element asked)");
	// the third entry: answered from the new answer
	s.U32();
	const Element* e2 = ListOf(a)[2];
	const bool eq2 = Slot<CompareFn>(e2, 0x18)(e2, NULL, F(s));
	Check(eq2 && s.pos == s.data.size() && g_srv.compares == 2, "broken: the rest answered from the new answer");
	// a position the prediction did not expect (the EXE skipped a byte): the same drop
	Open(kCity, H(0x10007, 1));
	ExeStream p;
	p.data = Payload(std::vector<uint32_t>(idx, idx + 3));
	p.U32();
	p.U32();
	Slot<CompareFn>(e0, 0x18)(e0, NULL, F(p));
	// the EXE calls element 1 without reading its index first: it stands 4 bytes earlier than the prediction says (the
	// fallback then reads value bytes as an index: the server's different-list answer ends it, as it must)
	const long before = GetStats().broken;
	which = 0;
	try
	{
		Slot<CompareFn>(ListOf(a)[1], 0x18)(ListOf(a)[1], NULL, F(p));
	}
	catch (const TestStop& t)
	{
		which = t.which;
	}
	catch (const std::exception&)
	{
		which = 9;
	}
	Check(GetStats().broken == before + 1 && which != 9, "broken: an unexpected position drops the cache too", which);
}

// ---- 7. threads and the other slots ----------------------------------------------------------------------------------
struct ThreadArg
{
	const Element* e;
	ExeStream* s;
	int which;
};
DWORD WINAPI OtherThread(void* p)
{
	ThreadArg* t = static_cast<ThreadArg*>(p);
	try
	{
		Slot<CompareFn>(t->e, 0x18)(t->e, NULL, F(*t->s));
	}
	catch (const TestStop& x)
	{
		t->which = x.which;
	}
	catch (...)
	{
		t->which = 9;
	}
	return 0;
}

void TestThreadsAndSlots()
{
	Fresh("ii");
	Archive* a = Open(kPlayer, H(0x33, 2));
	ExeStream s;
	s.data = Payload(std::vector<uint32_t>(1, 0));
	s.pos = 8;
	ThreadArg t = {ListOf(a)[0], &s, 0};
	HANDLE th = CreateThread(NULL, 0, OtherThread, &t, 0, NULL);
	WaitForSingleObject(th, INFINITE);
	CloseHandle(th);
	EQ(t.which, 3, "thread: an element call from another thread than GetSyncArchive's: the generic stop");
	EQ(g_srv.compares, 0, "thread: no round trip for it");

	// the slots the receive path does not use: safe values, one LOUD line per slot
	Element* e = ListOf(a)[1];
	const long loud0 = LogCount("LOUD");
	ExeStream z;
	for (int pass = 0; pass < 2; ++pass)
	{
		Slot<StreamFn>(e, 0x04)(e, NULL, F(z));   // load
		Slot<StreamFn>(e, 0x0C)(e, NULL, F(z));   // save
		Slot<StreamFn>(e, 0x10)(e, NULL, F(z));   // saveDelta
		Slot<VoidFn>(e, 0x14)(e, NULL);           // clearDelta
		Slot<VoidFn>(e, 0x1C)(e, NULL);           // reset
		Slot<VoidFn>(e, 0x24)(e, NULL);           // setStackTraceRemark
		union
		{
			char raw[sizeof(std::string)];
			double align;
		} u;
		std::string* r = Slot<StrFn>(e, 0x2C)(e, NULL, reinterpret_cast<std::string*>(u.raw));   // toString
		Check(r && r->empty(), "slots: toString answers \"\"");
		r->~basic_string();
		Check(Slot<GetNameFn>(a, 0x04)(a, NULL, e) == NULL, "slots: the archive's getVariableName answers NULL (as VP's)");
		std::string nm("x");
		Slot<SetNameFn>(a, 0x08)(a, NULL, e, &nm);
		r = Slot<VarStrFn>(a, 0x0C)(a, NULL, reinterpret_cast<std::string*>(u.raw), e);
		Check(r && r->empty(), "slots: the archive's debugDump(var) answers \"\"");
		r->~basic_string();
		r = Slot<VarStrFn>(a, 0x10)(a, NULL, reinterpret_cast<std::string*>(u.raw), e);
		Check(r && r->empty(), "slots: the archive's stackTraceRemark answers \"\"");
		r->~basic_string();
	}
	EQ(LogCount("LOUD") - loud0, 11, "slots: eleven slots, one LOUD line each (not one per call)");
	EQ(GetStats().loudSlots, 11, "stats: eleven LOUD slots");
	EQ((long)z.reads + z.skips, 0, "slots: the stream untouched by them");
	EQ(g_srv.compares + g_srv.applies, 0, "slots: no round trip for them");
}
}  // namespace

int main(int argc, char** argv)
{
	bool expectFail = false;
	for (int i = 1; i < argc; ++i)
	{
		if (strcmp(argv[i], "--expect-fail") == 0) expectFail = true;
		if (strcmp(argv[i], "-v") == 0) g_verbose = true;
	}
	Install();
	TestWire();
	TestLayout();
	TestOff();
	TestCompare();
	TestStops();
	TestBroken();
	TestThreadsAndSlots();
	if (expectFail) EQ(kPadding, 4095, "expect-fail: a deliberately wrong expectation");
	ResetForTest();
	printf("sync_recv_unit: %d/%d checks passed\n", g_checks - g_failed, g_checks);
	return g_failed ? 1 : 0;
}
