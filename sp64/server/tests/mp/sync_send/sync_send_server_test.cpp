// sync_send_server_test.cpp - ticket 5438 (epic 5393 T7a): host test of the server's half of the sync check sends,
// server/src/remote/srv_remote_sync.cpp built with SRV_SYNC_SEND_OFFLINE (the checks and the encoding only: no DLL, no
// proxy, no runtime). The wire is the one proxy/src/proxy_sync_send.h decodes: after the engine handle, i32 player;
// unit and city: i32 id; plot: i32 x, i32 y; bytes (u32 length, the bytes, padded to 4); u32 pairs; pairs x (str, str).
//
//     sync_send_server_test.exe [--expect-fail]
//
// Output: "sync_send_server_test: N passed, M failed"; exit 0 when none failed. --expect-fail adds one deliberately wrong
// expectation (exit 1, one "FAIL line"). Driven by run_sync_send_server_test.py (clang-cl x64 and MSVC ASan x64).
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#define SRV_SYNC_SEND_OFFLINE 1
#include "srv_remote_sync.h"
#include "vpipc/marshal.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

using namespace SrvRemoteSync;

namespace
{
int g_pass = 0, g_fail = 0;

void Check(bool ok, const char* what)
{
	if (ok)
		++g_pass;
	else
	{
		++g_fail;
		printf("FAIL line: %s\n", what);
	}
}

std::vector<char> Pat(uint32_t n, uint32_t seed)
{
	std::vector<char> b(n);
	for (uint32_t i = 0; i < n; ++i) b[i] = (char)Pattern(i, seed);
	return b;
}

bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

void TestRefusal()
{
	std::vector<char> one(1, 'x');
	Check(Refusal(kPlayer, &one[0], 1, 0).empty(), "one byte, no pairs: may cross");
	Check(Has(Refusal(kPlayer, NULL, 0, 0), "empty stream"), "(negative) an empty stream is refused: 'empty stream'");
	Check(Has(Refusal(kCity, &one[0], 0, 0), "empty stream"), "(negative) size 0 with a buffer is refused too");
	Check(Has(Refusal(kUnit, NULL, 8, 0), "no buffer"), "(negative) a size without a buffer is refused: 'no buffer'");
	std::vector<char> big(kMaxBytes + 1, 'y');
	Check(Refusal(kUnit, &big[0], kMaxBytes, 0).empty(), "exactly 1 MiB may cross");
	Check(Has(Refusal(kUnit, &big[0], kMaxBytes + 1, 0), "over the limit of 1048576 bytes"),
	      "(negative) 1 MiB + 1 is refused: 'over the limit of 1048576 bytes'");
	Check(Refusal(kPlot, &one[0], 1, kMaxCallStacks).empty(), "65536 call-stack pairs may cross");
	Check(Has(Refusal(kPlot, &one[0], 1, kMaxCallStacks + 1), "call-stack pairs"),
	      "(negative) 65537 call-stack pairs are refused");
	Check(Has(Refusal(kCity, NULL, 0, 0), "city"), "the refusal names the kind");
}

// Reads one encoded CALL argument list back, field by field
struct Back
{
	int player, a, b;
	std::vector<char> bytes;
	CallStacks cs;
	bool ok, exact;
};

Back Read(Kind k, const vpipc::Writer& w)
{
	Back r;
	r.a = r.b = 0;
	vpipc::Reader rd(w.data(), w.size());
	r.player = rd.i32();
	if (k == kUnit || k == kCity) r.a = rd.i32();
	if (k == kPlot)
	{
		r.a = rd.i32();
		r.b = rd.i32();
	}
	uint32_t n = 0;
	const uint8_t* p = rd.bytes(&n);
	if (p && n) r.bytes.assign(reinterpret_cast<const char*>(p), reinterpret_cast<const char*>(p) + n);
	const uint32_t pairs = rd.u32();
	for (uint32_t i = 0; i < pairs && rd.ok(); ++i)
	{
		const char* f = rd.cstr();
		const char* s = rd.cstr();
		r.cs.push_back(std::make_pair(std::string(f ? f : "?"), std::string(s ? s : "?")));
	}
	r.ok = rd.ok();
	r.exact = rd.remaining() == 0;
	return r;
}

void TestEncode()
{
	std::vector<uint8_t> scratch(64);
	{
		vpipc::Writer w;
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		const std::vector<char> b = Pat(37, 1);
		Encode(w, kPlayer, 3, 0, 0, &b[0], 37, CallStacks());
		Back r = Read(kPlayer, w);
		Check(r.ok && r.exact && r.player == 3 && r.bytes == b && r.cs.empty(), "player: encoded and read back");
		// the exact words: player, length, 37 bytes padded to 40, pairs 0
		Check(w.size() == 4 + 4 + 40 + 4, "player: 52 bytes on the wire");
		uint32_t w0, w1, wl;
		memcpy(&w0, w.data(), 4);
		memcpy(&w1, w.data() + 4, 4);
		memcpy(&wl, w.data() + 48, 4);
		Check(w0 == 3 && w1 == 37 && wl == 0, "player: words player, length, ..., pairs 0");
		Check(memcmp(w.data() + 8, &b[0], 37) == 0, "player: the bytes in place");
	}
	{
		vpipc::Writer w;
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		const std::vector<char> b = Pat(1, 2);
		Encode(w, kCity, 1, 8193, 0, &b[0], 1, CallStacks());
		Back r = Read(kCity, w);
		Check(r.ok && r.exact && r.player == 1 && r.a == 8193 && r.bytes == b, "city: player, id, one byte");
	}
	{
		vpipc::Writer w;
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		const std::vector<char> b = Pat(300, 3);
		Encode(w, kUnit, 2, 16385, 0, &b[0], 300, CallStacks());
		Back r = Read(kUnit, w);
		Check(r.ok && r.exact && r.player == 2 && r.a == 16385 && r.bytes == b, "unit: player, id, 300 bytes");
	}
	{
		vpipc::Writer w;
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		const std::vector<char> b = Pat(4, 4);
		Encode(w, kPlot, 0, 12, 34, &b[0], 4, CallStacks());
		Back r = Read(kPlot, w);
		Check(r.ok && r.exact && r.player == 0 && r.a == 12 && r.b == 34 && r.bytes == b, "plot: player, x, y");
	}
	{
		vpipc::Writer w;
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		const std::vector<char> b = Pat(16, 5);
		CallStacks cs;
		cs.push_back(std::make_pair(std::string("CvPlayer::m_iGold"), std::string("stack0")));
		cs.push_back(std::make_pair(std::string("CvPlayer::m_iScore"), std::string("stack1")));
		Encode(w, kPlayer, 5, 0, 0, &b[0], 16, cs);
		Back r = Read(kPlayer, w);
		Check(r.ok && r.exact && r.cs == cs, "player: two call-stack pairs, in order");
	}
	{
		vpipc::Writer w;
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		const std::vector<char> b = Pat(kMaxBytes, 6);
		Encode(w, kCity, 1, 7, 0, &b[0], kMaxBytes, CallStacks());
		Back r = Read(kCity, w);
		Check(r.ok && r.exact && r.bytes.size() == kMaxBytes && r.bytes == b, "city: 1 MiB crosses whole");
	}
}

void TestPatternAndNames()
{
	Check(Pattern(0, 1) == 17 && Pattern(1, 1) == 148 && Pattern(2, 0) == 6, "the test pattern's reference values");
	Check(strcmp(KindName(kUnit), "unit") == 0 && strcmp(KindName(kPlot), "plot") == 0 &&
	          strcmp(KindName(kCity), "city") == 0 && strcmp(KindName(kPlayer), "player") == 0,
	      "the kind names");
}
}  // namespace

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	const bool expectFail = argc > 1 && strcmp(argv[1], "--expect-fail") == 0;
	TestRefusal();
	TestEncode();
	TestPatternAndNames();
	if (expectFail) Check(kMaxBytes == 1000000u, "deliberately wrong: kMaxBytes 1000000");
	printf("sync_send_server_test: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
