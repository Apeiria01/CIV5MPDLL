// sync_send_unit.cpp - offline test of the core of the send half of the multiplayer sync checks (ticket 5438, epic 5393
// T7a; research/07-architecture-decisions/design-2026-12-08-mp-real-sync-checks.md 3.2): proxy/src/proxy_sync_send.cpp
// built with VP_SYNC_SEND_OFFLINE, so only the core is compiled (no proxy runtime, no DLL header): the FMemoryStream
// look-alike, the decode of the server's CALL arguments and the delivery to a stand-in of the EXE's send. Nothing of the
// EXE is read (D83): what the EXE reads is the knowledge base's description (research/03-dll-engine-boundary/
// sync-archives-multiplayer.md 3.2: the stream's word at +0x14 and the virtual GetEOF at +0x30; the vector's words +4/+8).
//
//     sync_send_unit.exe [--expect-fail] [-v]
//
// Built twice by test_sync_send.py: with the proxy's toolchain (clang-cl -m32, the VC9 headers: the vector's VC9 layout
// is checked word by word there) and with MSVC /fsanitize=address (x86; the vector's words are checked against that
// STL's own layout). --expect-fail adds one deliberately wrong expectation (the program's own failure path: exit 1, one
// "FAIL line", the summary one short).
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#define VP_SYNC_SEND_OFFLINE 1
#include "proxy_sync_send.h"
#include "vpipc/marshal.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ProxySyncSend;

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
// A function, not a macro: each argument is evaluated once (several are calls with side effects)
void EQ(long a, long b, const char* what) { Check(a == b, what, a, b); }

uint32_t Word(const void* o, unsigned off)
{
	uint32_t w;
	memcpy(&w, static_cast<const char*>(o) + off, 4);
	return w;
}
uint8_t Byte(const void* o, unsigned off) { return static_cast<const uint8_t*>(o)[off]; }

// The pattern the tests and the server's test trigger write: byte i of a stream with seed s (srv_remote_sync.cpp
// Pattern, test_sync_send.py pattern()).
uint8_t Pat(uint32_t i, uint32_t seed) { return (uint8_t)(i * 131u + seed * 17u); }

// ---- the look-alike's slots, called by vtable offset as the EXE calls them (thiscall: `this` in ecx, the callee pops
// the stack arguments; a __fastcall pointer with a dummy edx argument has the same contract) -----------------------
void** Vt(void* o) { return *reinterpret_cast<void***>(o); }
template <class F> F Slot(void* o, unsigned off) { return reinterpret_cast<F>(Vt(o)[off / 4]); }
typedef unsigned int(__fastcall* U0)(void* self, void* edx);
typedef bool(__fastcall* B0)(void* self, void* edx);
typedef void(__fastcall* V0)(void* self, void* edx);
typedef void(__fastcall* V1)(void* self, void* edx, unsigned int a);
typedef void(__fastcall* VP)(void* self, void* edx, void* p);
typedef unsigned int(__fastcall* RW)(void* self, void* edx, unsigned int n, const void* buf);
typedef void(__fastcall* RE)(void* self, void* edx, std::exception& e);
typedef void(__fastcall* InitFn)(void* self, void* edx, int size, const void* data, bool realloc);

// ---- 1. layout: FMemoryStream.h's 48 bytes (FDataStream: vtable, m_bEnableCB, m_eEndianness, m_uiBytesRead,
// m_uiPosition; FMemoryStream: m_pStart +0x14, m_pData, m_pStop, m_pEndOfBuffer, two bools, pool, tag) ---------------
void TestLayout()
{
	EQ(sizeof(Stream), 48, "sizeof(Stream) is FMemoryStream's 48 bytes on x86");
	std::vector<char> buf(37);
	for (uint32_t i = 0; i < 37; ++i) buf[i] = (char)Pat(i, 1);
	Stream s(&buf[0], 37);
	const void* o = &s;
	Check(Word(o, 0) != 0, "the vtable pointer at +0x00");
	EQ(Byte(o, 4), 0, "m_bEnableCB (+0x04) false");
	EQ(Word(o, 8), 1, "m_eEndianness (+0x08) FEndian::ENDIAN_LITTLE");
	EQ(Word(o, 0x0C), 0, "m_uiBytesRead (+0x0C) 0");
	EQ(Word(o, 0x10), 0, "m_uiPosition (+0x10) 0");
	EQ(Word(o, 0x14), (uint32_t)(uintptr_t)&buf[0], "m_pStart (+0x14): the word the EXE's inlined GetBuf reads");
	EQ(Word(o, 0x18), (uint32_t)(uintptr_t)&buf[0], "m_pData (+0x18) = the start (nothing read)");
	EQ(Word(o, 0x1C), (uint32_t)(uintptr_t)&buf[0] + 37, "m_pStop (+0x1C) = start + size");
	EQ(Word(o, 0x20), (uint32_t)(uintptr_t)&buf[0] + 37, "m_pEndOfBuffer (+0x20) = start + size");
	EQ(Byte(o, 0x24), 0, "m_bRealloc (+0x24) false");
	EQ(Byte(o, 0x25), 0, "m_bReallocMin (+0x25) false");
	EQ(Word(o, 0x28), 0, "m_uMemoryPool (+0x28) 0");
	EQ(Word(o, 0x2C), 0, "m_uMemoryTag (+0x2C) 0");
	EQ(UnexpectedCalls(), 0, "building the look-alike calls none of its slots");
}

// ---- 2. the virtual order (FDataStream.h, then FMemoryStream.h's own Init and Uninit), slot by slot ---------------
void TestSlots()
{
	std::vector<char> buf(37);
	for (uint32_t i = 0; i < 37; ++i) buf[i] = (char)Pat(i, 2);
	Stream s(&buf[0], 37);
	void* o = &s;
	const long u0 = UnexpectedCalls();
	EQ(Slot<U0>(o, 0x30)(o, 0), 37, "+0x30 GetEOF = the size (the one virtual the EXE's send calls)");
	EQ(UnexpectedCalls(), u0, "GetEOF is not counted as unexpected");
	EQ(Slot<U0>(o, 0x34)(o, 0), 37, "+0x34 GetSizeLeft = size - position");
	EQ(Slot<U0>(o, 0x20)(o, 0), 0, "+0x20 GetPosition 0");
	EQ(Slot<B0>(o, 0x14)(o, 0), 0, "+0x14 AtEnd false at the start");
	char four[4] = {0};
	EQ(Slot<RW>(o, 0x04)(o, 0, 4, four), 4, "+0x04 ReadIt(4) reads 4 bytes");
	Check(memcmp(four, &buf[0], 4) == 0, "ReadIt copied the first 4 bytes");
	EQ(Slot<U0>(o, 0x20)(o, 0), 4, "GetPosition 4 after ReadIt(4)");
	EQ(Slot<U0>(o, 0x34)(o, 0), 33, "GetSizeLeft 33");
	Slot<V1>(o, 0x0C)(o, 0, 10);
	EQ(Slot<U0>(o, 0x20)(o, 0), 14, "+0x0C Skip(10): position 14");
	Slot<V0>(o, 0x10)(o, 0);
	EQ(Slot<U0>(o, 0x20)(o, 0), 0, "+0x10 Rewind: position 0");
	Slot<V1>(o, 0x24)(o, 0, 20);
	EQ(Slot<U0>(o, 0x20)(o, 0), 20, "+0x24 SetPosition(20)");
	Slot<V1>(o, 0x24)(o, 0, 1000);
	EQ(Slot<U0>(o, 0x20)(o, 0), 37, "SetPosition past the end stops at the end");
	EQ(Slot<B0>(o, 0x14)(o, 0), 1, "AtEnd true at the end");
	char big[64];
	EQ(Slot<RW>(o, 0x04)(o, 0, 4, big), 0, "ReadIt at the end reads nothing (no throw, no read past the buffer)");
	Slot<V0>(o, 0x10)(o, 0);
	Slot<V0>(o, 0x18)(o, 0);
	EQ(Slot<U0>(o, 0x20)(o, 0), 37, "+0x18 FastFwd: position at the end");
	EQ(Slot<U0>(o, 0x1C)(o, 0), 37, "+0x1C GetBytesUsed = the size");
	memset(big, 0x5A, sizeof(big));
	Slot<VP>(o, 0x38)(o, 0, big);
	Check(memcmp(big, &buf[0], 37) == 0 && (uint8_t)big[37] == 0x5A, "+0x38 CopyToMem copies exactly the size");
	EQ(Slot<RW>(o, 0x08)(o, 0, 4, "abcd"), 0, "+0x08 WriteIt refused (the look-alike is read only)");
	Check(memcmp(&buf[0], four, 4) == 0, "WriteIt changed no byte");
	Slot<V0>(o, 0x28)(o, 0);
	Slot<V0>(o, 0x2C)(o, 0);
	EQ(Slot<U0>(o, 0x30)(o, 0), 37, "+0x28 Truncate and +0x2C Flush change nothing (the size stays)");
	Slot<InitFn>(o, 0x40)(o, 0, 0, NULL, false);
	Slot<V0>(o, 0x44)(o, 0);
	EQ(Slot<U0>(o, 0x30)(o, 0), 37, "+0x40 Init and +0x44 Uninit (FMemoryStream's own virtuals) change nothing");
	EQ(Word(o, 0x14), (uint32_t)(uintptr_t)&buf[0], "the buffer word is unchanged after every slot");
	bool caught = false;
	try
	{
		std::runtime_error e("sync_send_unit");
		Slot<RE>(o, 0x3C)(o, 0, e);
	}
	catch (const std::exception&)
	{
		caught = true;
	}
	Check(caught, "+0x3C RaiseException throws, as FDataStream's does");
	// every slot but GetEOF counted once per call: GetPosition x7, GetSizeLeft x2, AtEnd x2, ReadIt x2, Skip, Rewind x2,
	// SetPosition x2, FastFwd, GetBytesUsed, CopyToMem, WriteIt, Truncate, Flush, Init, Uninit, RaiseException
	EQ(UnexpectedCalls() - u0, 27, "every slot the EXE's send does not call is counted (27 calls)");
	EQ(UnexpectedSlotsLogged(), 16, "one LOUD line per slot (16 slots), not per call");
}

// ---- 3. decode of the server's CALL arguments (after the engine handle) -------------------------------------------
struct Payload
{
	std::vector<uint8_t> scratch;
	vpipc::Writer w;
	Payload() : scratch(64) { w.reset(&scratch[0], (uint32_t)scratch.size(), true); }
	vpipc::Reader Reader() const { return vpipc::Reader(w.data(), w.size()); }
};

std::vector<char> PatBytes(uint32_t n, uint32_t seed)
{
	std::vector<char> b(n);
	for (uint32_t i = 0; i < n; ++i) b[i] = (char)Pat(i, seed);
	return b;
}

// The server's encoding (srv_remote_sync.cpp Encode): i32 player; unit, city: i32 id; plot: i32 x, i32 y; bytes; u32
// pairs; pairs x (str, str).
void Put(Payload& p, Kind k, int player, int a, int b, const std::vector<char>& bytes, int pairs, int declaredPairs = -1)
{
	p.w.i32(player);
	if (k == kUnit || k == kCity) p.w.i32(a);
	if (k == kPlot)
	{
		p.w.i32(a);
		p.w.i32(b);
	}
	p.w.bytes(bytes.empty() ? NULL : &bytes[0], (uint32_t)bytes.size());
	p.w.u32((uint32_t)(declaredPairs >= 0 ? declaredPairs : pairs));
	for (int i = 0; i < pairs; ++i)
	{
		char f[32], s[32];
		sprintf_s(f, "var%d", i);
		sprintf_s(s, "stack%d", i);
		p.w.str(f);
		p.w.str(s);
	}
}

void TestDecode()
{
	{
		Payload p;
		Put(p, kPlayer, 3, 0, 0, PatBytes(37, 1), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlayer, r, m), kOk, "player: decodes");
		Check(m.kind == kPlayer && m.player == 3 && m.bytes.size() == 37 && m.callStacks.empty(), "player: fields");
		Check(m.bytes == PatBytes(37, 1), "player: the bytes, copied");
	}
	{
		Payload p;
		Put(p, kCity, 1, 8193, 0, PatBytes(1, 2), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kCity, r, m), kOk, "city: decodes");
		Check(m.player == 1 && m.id == 8193 && m.bytes.size() == 1, "city: player, id, one byte");
	}
	{
		Payload p;
		Put(p, kUnit, 2, 16385, 0, PatBytes(300, 3), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kUnit, r, m), kOk, "unit: decodes");
		Check(m.player == 2 && m.id == 16385 && m.bytes == PatBytes(300, 3), "unit: player, id, 300 bytes");
	}
	{
		Payload p;
		Put(p, kPlot, 0, 12, 34, PatBytes(4, 4), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlot, r, m), kOk, "plot: decodes");
		Check(m.player == 0 && m.x == 12 && m.y == 34 && m.bytes.size() == 4, "plot: player, x, y");
	}
	{
		Payload p;
		Put(p, kPlayer, 5, 0, 0, PatBytes(16, 5), 2);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlayer, r, m), kOk, "player with two call-stack pairs: decodes");
		Check(m.callStacks.size() == 2 && m.callStacks[0].first == "var0" && m.callStacks[0].second == "stack0" &&
		          m.callStacks[1].first == "var1" && m.callStacks[1].second == "stack1",
		      "the call-stack pairs, in order");
	}
	{
		Payload p;
		Put(p, kCity, 1, 7, 0, PatBytes(kMaxBytes, 6), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kCity, r, m), kOk, "a stream of exactly 1 MiB (the limit) decodes");
		EQ(m.bytes.size(), kMaxBytes, "1 MiB copied");
	}
	// negatives
	{
		Payload p;
		Put(p, kPlayer, 3, 0, 0, std::vector<char>(), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlayer, r, m), kEmpty, "(negative) an empty stream: kEmpty");
		Check(m.bytes.empty(), "(negative) nothing copied for an empty stream");
	}
	{
		Payload p;
		Put(p, kUnit, 2, 9, 0, PatBytes(kMaxBytes + 1, 7), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kUnit, r, m), kTooLarge, "(negative) a stream over 1 MiB: kTooLarge");
		Check(m.bytes.empty(), "(negative) nothing copied for a stream over 1 MiB");
	}
	{
		Payload p;
		Put(p, kPlayer, 5, 0, 0, PatBytes(16, 5), 1, 3);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlayer, r, m), kBadArguments, "(negative) 3 pairs declared, 1 carried: kBadArguments");
	}
	{
		Payload p;
		Put(p, kPlayer, 5, 0, 0, PatBytes(16, 5), 0, (int)kMaxCallStacks + 1);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlayer, r, m), kBadArguments, "(negative) more call-stack pairs than the limit: kBadArguments");
	}
	{
		Payload p;
		Put(p, kCity, 1, 8193, 0, PatBytes(40, 2), 0);
		vpipc::Reader r(p.w.data(), p.w.size() - 8);   // cut inside the stream's bytes: the object is missing its end
		Message m;
		EQ(Decode(kCity, r, m), kBadArguments, "(negative) a payload cut short: kBadArguments");
	}
	{
		Payload p;
		Put(p, kUnit, 2, 16385, 0, PatBytes(8, 3), 0);
		p.w.u32(0xDEADBEEFu);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kUnit, r, m), kBadArguments, "(negative) bytes left over after the last pair: kBadArguments");
	}
	{
		Payload p;
		Put(p, kPlot, 0, 40000, 34, PatBytes(4, 4), 0);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode(kPlot, r, m), kBadArguments, "(negative) a plot x outside a short: kBadArguments");
	}
	{
		Payload p;
		p.w.i32(3);
		vpipc::Reader r = p.Reader();
		Message m;
		EQ(Decode((Kind)7, r, m), kBadArguments, "(negative) an unknown kind: kBadArguments");
	}
}

// ---- 4. delivery: the look-alikes on the stack, alive only for the EXE's call --------------------------------------
struct Seen
{
	int calls;
	Kind kind;
	uint32_t words[12];
	uint32_t eof;
	uint32_t vecFirst, vecLast;
	size_t pairs;
	std::string first0;
	long liveDuring;
	Seen() : calls(0), kind(kPlayer), eof(0), vecFirst(1), vecLast(2), pairs(0), liveDuring(0) {}
};
Seen g_seen;

void FakeExe(void* exe, const Message& m, Stream& s, const CallStacks& v)
{
	(void)exe;
	++g_seen.calls;
	g_seen.kind = m.kind;
	memcpy(g_seen.words, &s, sizeof(g_seen.words));
	g_seen.eof = Slot<U0>(&s, 0x30)(&s, 0);
	g_seen.pairs = v.size();
	g_seen.vecFirst = v.empty() ? 0u : (uint32_t)(uintptr_t)&v[0];
	g_seen.vecLast = v.empty() ? 0u : (uint32_t)(uintptr_t)(&v[0] + v.size());
	g_seen.first0 = v.empty() ? std::string() : v[0].first;
	g_seen.liveDuring = LiveStreams();
}

void TestDeliver()
{
	int exeObject = 0;
	{
		Message m;
		m.kind = kUnit;
		m.player = 2;
		m.id = 16385;
		m.bytes = PatBytes(300, 3);
		g_seen = Seen();
		EQ(Deliver(&exeObject, m, &FakeExe), kOk, "deliver a unit check");
		EQ(g_seen.calls, 1, "the EXE's send called once");
		EQ(g_seen.kind, kUnit, "with the unit kind");
		EQ(g_seen.words[0x14 / 4], (uint32_t)(uintptr_t)&m.bytes[0], "the stream's +0x14 is the message's own copy");
		EQ(g_seen.eof, 300, "GetEOF 300 inside the call");
		EQ(g_seen.pairs, 0, "an empty call-stack vector (a release DLL's)");
		EQ(g_seen.liveDuring, 1, "one look-alike alive during the call");
		EQ(LiveStreams(), 0, "none alive after the call (the look-alike lives only for the call)");
	}
	{
		Message m;
		m.kind = kPlayer;
		m.player = 5;
		m.bytes = PatBytes(16, 5);
		m.callStacks.push_back(std::make_pair(std::string("var0"), std::string("stack0")));
		m.callStacks.push_back(std::make_pair(std::string("var1"), std::string("stack1")));
		g_seen = Seen();
		EQ(Deliver(&exeObject, m, &FakeExe), kOk, "deliver a player check with two pairs");
		EQ(g_seen.pairs, 2, "the vector carries both pairs");
		Check(g_seen.first0 == "var0", "the first pair's first string");
		EQ(g_seen.vecLast - g_seen.vecFirst, 2 * sizeof(std::pair<std::string, std::string>),
		   "the vector's elements are contiguous pairs");
	}
	{
		Message m;
		m.kind = kCity;
		m.bytes = PatBytes(4, 1);
		g_seen = Seen();
		EQ(Deliver(NULL, m, &FakeExe), kNoEngine, "(negative) no EXE object: kNoEngine");
		EQ(g_seen.calls, 0, "(negative) the send is not called without an EXE object");
		m.bytes.clear();
		EQ(Deliver(&exeObject, m, &FakeExe), kEmpty, "(negative) an empty message is not delivered: kEmpty");
		m.bytes = PatBytes(kMaxBytes + 1, 1);
		EQ(Deliver(&exeObject, m, &FakeExe), kTooLarge, "(negative) a message over 1 MiB is not delivered: kTooLarge");
		EQ(g_seen.calls, 0, "(negative) no call for any of them");
		EQ(LiveStreams(), 0, "(negative) no look-alike left alive");
	}
}

// ---- 5. the texts --------------------------------------------------------------------------------------------------
void TestTexts()
{
	Check(strcmp(KindName(kUnit), "unit") == 0 && strcmp(KindName(kPlot), "plot") == 0 &&
	          strcmp(KindName(kCity), "city") == 0 && strcmp(KindName(kPlayer), "player") == 0,
	      "the kind names");
	Check(strstr(ResultText(kEmpty), "empty") != NULL, "kEmpty's text says empty");
	Check(strstr(ResultText(kTooLarge), "1 MiB") != NULL, "kTooLarge's text names the limit");
	Check(strstr(ResultText(kNoEngine), "engine") != NULL, "kNoEngine's text names the engine object");
	Check(strcmp(ResultText(kOk), "sent") == 0, "kOk's text");
}

std::string g_lastLog;
void Sink(const char* line)
{
	g_lastLog = line ? line : "";
	if (g_verbose) printf("log: %s\n", g_lastLog.c_str());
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
	SetLogSink(&Sink);
	TestLayout();
	TestSlots();
	Check(g_lastLog.find("LOUD") != std::string::npos, "the unexpected slots' lines are LOUD lines");
	TestDecode();
	TestDeliver();
	TestTexts();
	if (expectFail) EQ(sizeof(Stream), 44, "deliberately wrong: sizeof(Stream) 44");
	printf("sync_send_unit: %d/%d checks passed\n", g_checks - g_failed, g_checks);
	return g_failed ? 1 : 0;
}
