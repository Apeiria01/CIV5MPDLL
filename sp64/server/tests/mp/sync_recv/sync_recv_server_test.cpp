// sync_recv_server_test.cpp - ticket 5439 (epic 5393 T7b): host test of the server's half of the receive path of the
// multiplayer sync checks, server/src/remote/srv_remote_sync.cpp built with SRV_SYNC_SEND_OFFLINE (the receive core and
// its wire only: no DLL, no proxy, no runtime). The core runs every entry of a received check's payload on an object's
// variable list (RecvVars; here a stand-in with three value types: int 4 bytes, a vector u32 count + 4 x count, bool 1
// byte) and answers per entry; the wire is the one proxy/src/proxy_sync_archive.h encodes and decodes.
//
//     sync_recv_server_test.exe [--expect-fail]
//
// Output: "sync_recv_server_test: N passed, M failed"; exit 0 when none failed. --expect-fail adds one deliberately wrong
// expectation (exit 1, one "FAIL line"). Driven by run_sync_recv_server_test.py (clang-cl x64 and MSVC ASan x64).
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

bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

uint32_t Word(const uint8_t* p, uint32_t off)
{
	uint32_t w;
	memcpy(&w, p + off, 4);
	return w;
}

// A stand-in list: values as bytes, read from the payload as the DLL's readers would (a value past the end fails)
class Vars : public RecvVars
{
public:
	std::string types;
	std::vector<std::string> values;
	const char* m_p;
	uint32_t m_n;
	long steps;
	explicit Vars(const char* t) : types(t), m_p(NULL), m_n(0), steps(0)
	{
		for (size_t i = 0; i < types.size(); ++i)
			values.push_back(Value(i, 0));
	}
	std::string Value(size_t i, uint32_t salt) const
	{
		const uint32_t w = 1000u + (uint32_t)i * 7u + salt;
		std::string v;
		if (types[i] == 'i')
			v.assign((const char*)&w, 4);
		else if (types[i] == 'b')
			v.assign(1, (char)((i + salt) & 1));
		else
		{
			const uint32_t c = (uint32_t)(i % 3) + salt;
			v.assign((const char*)&c, 4);
			for (uint32_t j = 0; j < c; ++j)
			{
				const uint32_t e = w + j;
				v.append((const char*)&e, 4);
			}
		}
		return v;
	}
	virtual uint32_t Count() const { return (uint32_t)types.size(); }
	virtual std::string Name(uint32_t i) const
	{
		char sz[48];
		snprintf(sz, sizeof(sz), "CvTest::m_var%u", i);
		return sz;
	}
	virtual void Load(const char* p, uint32_t n)
	{
		m_p = p;
		m_n = n;
	}
	virtual bool Step(uint32_t op, uint32_t i, uint32_t pos, uint32_t* consumed, bool* equal, std::string* text,
	                  std::string* err)
	{
		++steps;
		const uint32_t left = m_n - pos;
		uint32_t sz = 0;
		if (types[i] == 'i')
			sz = 4;
		else if (types[i] == 'b')
			sz = 1;
		else if (left >= 4)
		{
			uint32_t c;
			memcpy(&c, m_p + pos, 4);
			sz = c <= (left - 4) / 4 ? 4 + 4 * c : 0xFFFFFFFFu;
		}
		else
			sz = 4;
		if (sz > left)
		{
			*err = "FMemoryStream::ReadIt: read past the end of the stream";
			return false;
		}
		*consumed = sz;
		const std::string v(m_p + pos, sz);
		if (op == kOpCompare)
		{
			*equal = v == values[i];
			if (!*equal) *text = "Variable Out Of Sync : " + Name(i);
		}
		else
			values[i] = v;
		return true;
	}
};

// count, then (index, value) per entry
std::vector<char> Payload(const Vars& v, const std::vector<uint32_t>& idx, const std::vector<std::string>& over)
{
	std::vector<char> b(4);
	const uint32_t c = (uint32_t)idx.size();
	memcpy(&b[0], &c, 4);
	for (size_t k = 0; k < idx.size(); ++k)
	{
		const char* pi = (const char*)&idx[k];
		b.insert(b.end(), pi, pi + 4);
		const std::string& s = k < over.size() && !over[k].empty() ? over[k]
		                       : idx[k] < v.values.size() ? v.values[idx[k]] : std::string(4, 'x');
		b.insert(b.end(), s.begin(), s.end());
	}
	return b;
}

// What the proxy sends: the rest of the payload after the count and the first index; first = that index
std::vector<char> Rest(const std::vector<char>& p) { return std::vector<char>(p.begin() + 8, p.end()); }
uint32_t First(const std::vector<char>& p) { return Word((const uint8_t*)&p[0], 4); }

void TestRun()
{
	Vars v("ivbivi");
	const uint32_t all[] = {0, 1, 2, 3, 4, 5};
	std::vector<char> p = Payload(v, std::vector<uint32_t>(all, all + 6), std::vector<std::string>());
	std::vector<char> rest = Rest(p);
	RecvResult r;
	std::string why;
	v.Load(&rest[0], (uint32_t)rest.size());
	bool ok = RunRecv(v, kOpCompare, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(ok && r.status == kRecvOk && r.entries.size() == 6, "equal: six entries answered");
	bool allEq = true, idxOk = true;
	uint32_t total = 0;
	for (size_t k = 0; k < r.entries.size(); ++k)
	{
		allEq &= r.entries[k].equal && r.entries[k].text.empty();
		idxOk &= r.entries[k].index == all[k];
		total += r.entries[k].consumed + (k ? 4 : 0);
	}
	Check(allEq, "equal: every entry equal, no text");
	Check(idxOk, "equal: the indexes in the payload's order");
	Check(total == rest.size(), "equal: the consumed bytes and the indexes cover the payload exactly");
	Check(r.entries.size() == 6 && r.entries[1].consumed == 4 + 4 * 1 && r.entries[2].consumed == 1,
	      "equal: the consumed bytes per type (vector of 1: 8, bool: 1)");

	// one differing variable, in another order
	const uint32_t sub[] = {4, 1, 3};
	std::vector<std::string> over(3);
	over[1] = v.Value(1, 1);
	p = Payload(v, std::vector<uint32_t>(sub, sub + 3), over);
	rest = Rest(p);
	v.Load(&rest[0], (uint32_t)rest.size());
	ok = RunRecv(v, kOpCompare, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(ok && r.entries.size() == 3 && r.entries[0].equal && !r.entries[1].equal && r.entries[2].equal,
	      "differ: exactly the second entry differs");
	Check(r.entries.size() == 3 && r.entries[1].text == "Variable Out Of Sync : CvTest::m_var1",
	      "differ: the differing variable's text rides on the answer");
	// the apply of the same message
	v.Load(&rest[0], (uint32_t)rest.size());
	ok = RunRecv(v, kOpApply, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(ok && r.entries.size() == 3 && v.values[1] == over[1], "apply: every entry applied; the sender's value taken");
	v.Load(&rest[0], (uint32_t)rest.size());
	ok = RunRecv(v, kOpCompare, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(ok && r.entries.size() == 3 && r.entries[1].equal, "apply: the message compares equal afterwards");

	// an index >= N: different list, nothing run after it
	const uint32_t bad[] = {0, 9, 1};
	p = Payload(v, std::vector<uint32_t>(bad, bad + 3), std::vector<std::string>());
	rest = Rest(p);
	v.Load(&rest[0], (uint32_t)rest.size());
	v.steps = 0;
	ok = RunRecv(v, kOpCompare, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(ok && r.status == kRecvDifferentList && r.badIndex == 9 && r.n == 6, "past N: different list, the index, N");
	Check(v.steps == 1, "past N: nothing run after the bad index (one step: entry 0)");
	ok = RunRecv(v, kOpApply, 6, &rest[0], (uint32_t)rest.size(), r, &why);
	Check(ok && r.status == kRecvDifferentList && r.badIndex == 6, "past N: a first index of N is a different list too");

	// cut short: a value past the end; 1 to 3 bytes where an index belongs
	p = Payload(v, std::vector<uint32_t>(all, all + 6), std::vector<std::string>());
	rest = Rest(p);
	rest.resize(rest.size() - 2);
	v.Load(&rest[0], (uint32_t)rest.size());
	why.clear();
	ok = RunRecv(v, kOpCompare, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(!ok && Has(why, "cut short") && Has(why, "read past the end"),
	      "(negative) cut short in a value: refused, 'cut short', the reader's reason");
	const uint32_t two[] = {0, 2};
	p = Payload(v, std::vector<uint32_t>(two, two + 2), std::vector<std::string>());
	rest = Rest(p);
	rest.resize(4 + 2);   // value 0, then 2 bytes of the next index
	v.Load(&rest[0], (uint32_t)rest.size());
	why.clear();
	ok = RunRecv(v, kOpCompare, First(p), &rest[0], (uint32_t)rest.size(), r, &why);
	Check(!ok && Has(why, "cut short") && Has(why, "index"), "(negative) 2 bytes where an index belongs: refused");
	why.clear();
	ok = RunRecv(v, 7, 0, &rest[0], (uint32_t)rest.size(), r, &why);
	Check(!ok && Has(why, "op"), "(negative) an unknown op is refused");
	why.clear();
	ok = RunRecv(v, kOpCompare, 0, NULL, 0, r, &why);
	Check(!ok && Has(why, "empty"), "(negative) an empty payload is refused (a first value always follows the index)");
}

void TestWire()
{
	std::vector<uint8_t> scratch(4096);
	vpipc::Writer w;
	// a request as the proxy writes it
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(kRecvMagic);
	w.u32(kOpCompare);
	w.u32(17);
	const char pay[5] = {1, 2, 3, 4, 5};
	w.bytes(pay, 5);
	vpipc::Reader r;
	r.reset(w.data(), w.size());
	RecvRequest q;
	std::string why;
	Check(DecodeRecvRequest(r, q, &why) && q.op == kOpCompare && q.first == 17 && q.n == 5 && memcmp(q.p, pay, 5) == 0,
	      "wire: a compare request decoded (op, first index, payload)");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(kRecvMagic);
	w.u32(kOpInfo);
	r.reset(w.data(), w.size());
	Check(DecodeRecvRequest(r, q, &why) && q.op == kOpInfo, "wire: an info request decoded");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(kRecvMagic);
	w.u32(kOpStop);
	w.str("the reason");
	r.reset(w.data(), w.size());
	Check(DecodeRecvRequest(r, q, &why) && q.op == kOpStop && q.reason == "the reason", "wire: a stop request decoded");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(0x12345678);
	w.u32(kOpInfo);
	r.reset(w.data(), w.size());
	why.clear();
	Check(!DecodeRecvRequest(r, q, &why) && Has(why, "magic"), "(negative) a request without the magic word is refused");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(kRecvMagic);
	w.u32(9);
	r.reset(w.data(), w.size());
	why.clear();
	Check(!DecodeRecvRequest(r, q, &why) && Has(why, "op"), "(negative) an unknown op is refused");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(kRecvMagic);
	w.u32(kOpApply);
	w.u32(3);
	r.reset(w.data(), w.size());
	why.clear();
	Check(!DecodeRecvRequest(r, q, &why), "(negative) an apply request cut short is refused");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	w.u32(kRecvMagic);
	w.u32(kOpInfo);
	w.u32(5);
	r.reset(w.data(), w.size());
	why.clear();
	Check(!DecodeRecvRequest(r, q, &why) && Has(why, "left over"), "(negative) bytes left over are refused");
	{
		std::vector<char> big(kMaxBytes + 1, 'z');
		w.reset(&scratch[0], (uint32_t)scratch.size(), true);
		w.u32(kRecvMagic);
		w.u32(kOpCompare);
		w.u32(0);
		w.bytes(&big[0], (uint32_t)big.size());
		r.reset(w.data(), w.size());
		why.clear();
		Check(!DecodeRecvRequest(r, q, &why) && Has(why, "1048576"), "(negative) a payload over 1 MiB is refused");
	}

	// answers, word by word
	Vars v("ivb");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	EncodeRecvInfo(w, true, &v);
	const uint8_t* d = w.data();
	Check(Word(d, 0) == kRecvOk && Word(d, 4) == 3, "wire: info answer: kRecvOk, N");
	r.reset(d + 8, w.size() - 8);
	uint32_t ln = 0;
	const char* s0 = r.cstr(&ln);
	Check(s0 && std::string(s0, ln) == "CvTest::m_var0", "wire: info answer: the names as str");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	EncodeRecvInfo(w, false, &v);
	Check(w.size() == 4 && Word(w.data(), 0) == kRecvOff, "wire: info answer with the switch off: kRecvOff alone");

	RecvResult res;
	RecvEntry e;
	e.index = 3, e.consumed = 4, e.equal = true;
	res.entries.push_back(e);
	e.index = 9, e.consumed = 12, e.equal = false, e.text = "t9";
	res.entries.push_back(e);
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	EncodeRecvReply(w, kOpCompare, res);
	d = w.data();
	Check(Word(d, 0) == kRecvOk && Word(d, 4) == 2 && Word(d, 8) == 3 && Word(d, 12) == 4 && Word(d, 16) == 1 &&
	          Word(d, 20) == 9 && Word(d, 24) == 12 && Word(d, 28) == 0,
	      "wire: compare answer: status, count, (index, consumed, equal) per entry");
	r.reset(d + 32, w.size() - 32);
	s0 = r.cstr(&ln);
	Check(s0 && std::string(s0, ln) == "t9" && r.remaining() == 0, "wire: compare answer: the text after a differing entry");
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	EncodeRecvReply(w, kOpApply, res);
	d = w.data();
	Check(w.size() == 24 && Word(d, 4) == 2 && Word(d, 8) == 3 && Word(d, 12) == 4 && Word(d, 16) == 9 && Word(d, 20) == 12,
	      "wire: apply answer: status, count, (index, consumed) per entry");
	RecvResult dl;
	dl.status = kRecvDifferentList;
	dl.badIndex = 600;
	dl.n = 345;
	w.reset(&scratch[0], (uint32_t)scratch.size(), true);
	EncodeRecvReply(w, kOpCompare, dl);
	d = w.data();
	Check(w.size() == 12 && Word(d, 0) == kRecvDifferentList && Word(d, 4) == 600 && Word(d, 8) == 345,
	      "wire: different-list answer: status, the index, N");
}
}  // namespace

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	const bool expectFail = argc > 1 && strcmp(argv[1], "--expect-fail") == 0;
	TestRun();
	TestWire();
	Check(kRecvMagic == 0x31525356u && kRecvMaxVars == 65536u, "the wire's constants");
	if (expectFail) Check(kRecvMagic == 0u, "deliberately wrong: kRecvMagic 0");
	printf("sync_recv_server_test: %d passed, %d failed\n", g_pass, g_fail);
	return g_fail ? 1 : 0;
}
