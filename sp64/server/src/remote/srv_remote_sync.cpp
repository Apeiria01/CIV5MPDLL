// srv_remote_sync.cpp - ticket 5438 (epic 5393 T7a, R1's send half): the server's bodies of the DLL's four sync check
// sends. What and why: srv_remote_sync.h; the proxy's side: proxy/src/proxy_sync_send.cpp; the design:
// research/07-architecture-decisions/design-2026-12-08-mp-real-sync-checks.md 3.2 (the upstream knowledge base, not
// carried in this fork).
//
// The crossing is a nested call on the calling thread's channel (kM_ICvEngineUtility4_send*SyncCheck), the way every
// other 'post' row of proxy/model/policy-table.tsv crosses today: the EXE waits in the call that led the DLL to its Sync*,
// and its own send makes no call back into the DLL (sync-archives-multiplayer.md 3.2, ticket 5380).
//
// Ticket 5439 (epic 5393 T7b, R1's receive half, form A; design note 3.1, 3.3): the server's side of the EXE's
// GetSyncArchive, the hand-written ServerHook_*_GetSyncArchive below (the wire: srv_remote_sync.h, "the receive half").
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SRV_SYNC_SEND_OFFLINE
#include "srv_remote.h"
#include "vp_ids.gen.h"
#include "server_hooks.gen.h"
#include <FireWorks/FMemoryStream.h>
#include <FireWorks/FAutoArchive.h>
#include <FireWorks/FAutoVariableBase.h>
#include <exception>
#endif
#include "srv_remote_sync.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace SrvRemoteSync
{
const char* KindName(Kind k)
{
	switch(k)
	{
	case kUnit: return "unit";
	case kPlot: return "plot";
	case kCity: return "city";
	case kPlayer: return "player";
	}
	return "?";
}

uint8_t Pattern(uint32_t i, uint32_t seed) { return (uint8_t)(i * 131u + seed * 17u); }

std::string Refusal(Kind k, const char* buf, uint32_t n, size_t pairs)
{
	char sz[320];
	if(n == 0)
		snprintf(sz, sizeof(sz), "the DLL's %s sync check has an empty stream (GetEOF 0; a sync check always carries its "
		         "count)", KindName(k));
	else if(!buf)
		snprintf(sz, sizeof(sz), "the DLL's %s sync check has no buffer for its %u bytes (GetBuf NULL)", KindName(k), n);
	else if(n > kMaxBytes)
		snprintf(sz, sizeof(sz), "the DLL's %s sync check's stream of %u bytes is over the limit of %u bytes",
		         KindName(k), n, kMaxBytes);
	else if(pairs > kMaxCallStacks)
		snprintf(sz, sizeof(sz), "the DLL's %s sync check carries %llu call-stack pairs, over the limit of %u",
		         KindName(k), (unsigned long long)pairs, kMaxCallStacks);
	else
		return std::string();
	return sz;
}

void Encode(vpipc::Writer& w, Kind k, int player, int a, int b, const char* buf, uint32_t n, const CallStacks& cs)
{
	w.i32(player);
	if(k == kUnit || k == kCity)
		w.i32(a);
	else if(k == kPlot)
	{
		w.i32(a);
		w.i32(b);
	}
	w.bytes(buf, n);
	w.u32((uint32_t)cs.size());
	for(size_t i = 0; i < cs.size(); ++i)
	{
		w.str(cs[i].first.c_str(), (uint32_t)cs[i].first.size());
		w.str(cs[i].second.c_str(), (uint32_t)cs[i].second.size());
	}
}

// ==================================================================================== the receive half (ticket 5439)
namespace
{
std::string Fmt(const char* fmt, ...)
{
	char sz[600];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(sz, sizeof(sz), fmt, ap);
	va_end(ap);
	return sz;
}

const char* OpName(uint32_t op)
{
	switch(op)
	{
	case kOpInfo: return "info";
	case kOpCompare: return "compare";
	case kOpApply: return "apply";
	case kOpStop: return "stop";
	}
	return "?";
}
}  // namespace

bool RunRecv(RecvVars& v, uint32_t op, uint32_t first, const char* p, uint32_t n, RecvResult& out, std::string* why)
{
	out = RecvResult();
	if(op != kOpCompare && op != kOpApply)
	{
		*why = Fmt("an unknown op %u", op);
		return false;
	}
	if(n == 0 || !p)
	{
		*why = Fmt("an empty payload (a value always follows the first index)");
		return false;
	}
	const uint32_t nVars = v.Count();
	uint32_t pos = 0, idx = first;
	for(;;)
	{
		if(idx >= nVars)
		{
			out.status = kRecvDifferentList;
			out.badIndex = idx;
			out.n = nVars;
			out.entries.clear();
			return true;
		}
		RecvEntry e;
		e.index = idx;
		uint32_t consumed = 0;
		bool equal = true;
		std::string text, err;
		if(!v.Step(op, idx, pos, &consumed, &equal, &text, &err))
		{
			*why = Fmt("the payload is cut short or does not fit this list: entry %u (variable %u, %s) at byte %u of %u: %s",
			           (unsigned)out.entries.size(), idx, v.Name(idx).c_str(), pos, n, err.c_str());
			return false;
		}
		if(consumed > n - pos)
		{
			*why = Fmt("the payload is cut short: entry %u (variable %u) took %u bytes at byte %u of %u",
			           (unsigned)out.entries.size(), idx, consumed, pos, n);
			return false;
		}
		e.consumed = consumed;
		e.equal = op == kOpCompare ? equal : true;
		if(!e.equal)
			e.text = text;
		out.entries.push_back(e);
		pos += consumed;
		if(pos == n)
			return true;
		if(n - pos < 4)
		{
			*why = Fmt("the payload is cut short: %u bytes left at byte %u where an index belongs", n - pos, pos);
			return false;
		}
		memcpy(&idx, p + pos, 4);
		pos += 4;
	}
}

bool DecodeRecvRequest(vpipc::Reader& r, RecvRequest& out, std::string* why)
{
	out = RecvRequest();
	const uint32_t magic = r.u32();
	if(!r.ok() || magic != kRecvMagic)
	{
		*why = Fmt("no magic word (0x%08X): not a sync archive request of this build's proxy", magic);
		return false;
	}
	out.op = r.u32();
	if(!r.ok())
	{
		*why = "cut short after the magic word";
		return false;
	}
	switch(out.op)
	{
	case kOpInfo:
		break;
	case kOpCompare:
	case kOpApply:
		out.first = r.u32();
		out.p = r.bytes(&out.n);
		if(r.ok() && out.n > kMaxBytes)
		{
			*why = Fmt("a payload of %u bytes, over the limit of %u bytes", out.n, kMaxBytes);
			return false;
		}
		break;
	case kOpStop:
	{
		uint32_t len = 0;
		const char* s = r.cstr(&len);
		if(s)
			out.reason.assign(s, len);
		break;
	}
	default:
		*why = Fmt("an unknown op %u", out.op);
		return false;
	}
	if(!r.ok())
	{
		*why = Fmt("the %s request is cut short", OpName(out.op));
		return false;
	}
	if(r.remaining() != 0)
	{
		*why = Fmt("the %s request has %u bytes left over", OpName(out.op), r.remaining());
		return false;
	}
	return true;
}

void EncodeRecvInfo(vpipc::Writer& w, bool on, const RecvVars* v)
{
	if(!on || !v)
	{
		w.u32(kRecvOff);
		return;
	}
	w.u32(kRecvOk);
	const uint32_t n = v->Count();
	w.u32(n);
	for(uint32_t i = 0; i < n; ++i)
	{
		const std::string s = v->Name(i);
		w.str(s.c_str(), (uint32_t)s.size());
	}
}

void EncodeRecvReply(vpipc::Writer& w, uint32_t op, const RecvResult& r)
{
	w.u32(r.status);
	if(r.status == kRecvDifferentList)
	{
		w.u32(r.badIndex);
		w.u32(r.n);
		return;
	}
	w.u32((uint32_t)r.entries.size());
	for(size_t i = 0; i < r.entries.size(); ++i)
	{
		const RecvEntry& e = r.entries[i];
		w.u32(e.index);
		w.u32(e.consumed);
		if(op == kOpCompare)
		{
			w.u32(e.equal ? 1u : 0u);
			if(!e.equal)
				w.str(e.text.c_str(), (uint32_t)e.text.size());
		}
	}
}

#ifndef SRV_SYNC_SEND_OFFLINE
namespace
{
int s_iOn = -1;
volatile LONG s_lOnReported = 0;
volatile LONG s_lSent[4] = {0, 0, 0, 0};

// The GetBuf word (m_pStart) of the DLL's stream: FMemoryStream's GetBuf is not in the server's FireWorks replacement,
// so the member is read through a pointer to member formed in a derived class (no object of it is ever made).
typedef char* FMemoryStream::*StartPtr;
struct BufOf : FMemoryStream
{
	static StartPtr Start() { return &BufOf::m_pStart; }
};

uint32_t Method(Kind k)
{
	switch(k)
	{
	case kUnit: return kM_ICvEngineUtility4_sendUnitSyncCheck;
	case kPlot: return kM_ICvEngineUtility4_sendPlotSyncCheck;
	case kCity: return kM_ICvEngineUtility4_sendCitySyncCheck;
	case kPlayer: return kM_ICvEngineUtility4_sendPlayerSyncCheck;
	}
	return 0;
}

__declspec(noreturn) void Stop(const std::string& why)
{
	const std::string s = "multiplayer: " + why + "; the game ends here (D118, ticket 5438)";
	SrvLog("remote: %s", s.c_str());
	SrvRemote::ReportAndExit(1, s.c_str());
}

std::string Ids(Kind k, int player, int a, int b)
{
	char sz[96];
	if(k == kPlot)
		snprintf(sz, sizeof(sz), " (player %d, plot %d,%d)", player, a, b);
	else if(k == kPlayer)
		snprintf(sz, sizeof(sz), " (player %d)", player);
	else
		snprintf(sz, sizeof(sz), " (player %d, %s %d)", player, KindName(k), a);
	return sz;
}

// One crossing. extraPairs (test only, VP_SERVER_TEST_SYNC_SEND=malformed): declares that many pairs more than it carries.
void Cross(Kind k, vpipc::Handle h, int player, int a, int b, const char* buf, uint32_t n, const CallStacks& cs,
           uint32_t extraPairs)
{
	vpipc::Channel& ch = SrvRt::Chan();
	const uint32_t uMethod = Method(k);
	vpipc::Writer& w = SrvRt::Begin(ch, uMethod);
	w.handle(h);
	if(!extraPairs)
		Encode(w, k, player, a, b, buf, n, cs);
	else
	{
		CallStacks none;
		Encode(w, k, player, a, b, buf, n, none);
		uint8_t* p = const_cast<uint8_t*>(w.data()) + w.size() - 4;   // the pair count, the last word written
		const uint32_t declared = extraPairs;
		memcpy(p, &declared, 4);
	}
	vpipc::Reader r;
	if(SrvRt::End(ch, uMethod, r))
	{
		SrvRt::DecodeCheck(uMethod, r);
		return;
	}
	// The proxy answered with a failure (its DispatchFail text, RemoteError) or the call failed otherwise (End has
	// logged it; a dead engine ended the process there already)
	vpipc::Reader m = r;
	const char* sz = m.cstr();
	Stop(std::string("the DLL's ") + KindName(k) + " sync check" + Ids(k, player, a, b) + " did not reach the EXE: the proxy "
	     "refused it: " + (sz ? sz : "no reason given"));
}
}  // namespace

bool On()
{
	if(s_iOn < 0)
		s_iOn = SrvCfgInt("mp_sync_send", 0) != 0 ? 1 : 0;
	return s_iOn == 1;
}

bool Send(Kind k, vpipc::Handle h, int player, int a, int b, FMemoryStream& s, const CallStacks& cs)
{
	if(!On())
		return false;
	if(InterlockedExchange(&s_lOnReported, 1) == 0)
		SrvRemote::Report("multiplayer: sync check sends served (server.cfg mp_sync_send=1, ticket 5438): the DLL's "
		                  "send{Unit,Plot,City,Player}SyncCheck cross to the EXE's own send");
	const uint32_t n = s.GetEOF();
	const char* buf = s.*(BufOf::Start());
	const std::string why = Refusal(k, buf, n, cs.size());
	if(!why.empty())
		Stop(why + Ids(k, player, a, b));
	Cross(k, h, player, a, b, buf, n, cs, 0);
	if(InterlockedIncrement(&s_lSent[k]) == 1)
		SrvLog("remote: multiplayer: the first %s sync check crossed%s: %u bytes, %u call-stack pairs (ticket 5438)",
		       KindName(k), Ids(k, player, a, b).c_str(), n, (unsigned)cs.size());
	return true;
}

// ---- the receive half (ticket 5439) --------------------------------------------------------------------------------
namespace
{
volatile LONG s_lRecvOnReported = 0;
volatile LONG s_lRecvOffReported = 0;
volatile LONG s_lFirstCompare[4] = {0, 0, 0, 0};
volatile LONG s_lDiffLines = 0;
volatile LONG s_lApplyLines = 0;

__declspec(noreturn) void StopRecv(const std::string& why)
{
	const std::string s = "multiplayer: " + why + "; the game ends here (D118, ticket 5439)";
	SrvLog("remote: %s", s.c_str());
	SrvRemote::ReportAndExit(1, s.c_str());
}

// FAutoArchive keeps its variables in the protected m_contents (FirePlace/include/FireWorks/FAutoArchive.h); a member
// pointer taken through a derived class reads it without a copy (as the upstream srv_mp_digest.cpp's ArchivePeek).
struct ContentsOf : public FAutoArchive
{
	static const std::vector<FAutoVariableBase*>& Get(const FAutoArchive& a) { return a.*(&ContentsOf::m_contents); }
};

// The DLL's archive (or the test's stand-in archive) as the receive core sees it: each step is the variable's own
// compare or loadDelta on an FMemoryStream over the message's payload, at the entry's byte.
class DllVars : public RecvVars
{
public:
	explicit DllVars(const std::vector<FAutoVariableBase*>& c) : m_c(c) {}
	virtual uint32_t Count() const { return (uint32_t)m_c.size(); }
	virtual std::string Name(uint32_t i) const
	{
		if(i >= m_c.size() || !m_c[i])
			return std::string("(none)");
		try
		{
			return m_c[i]->name();
		}
		catch(...)
		{
			return std::string("(name failed)");
		}
	}
	virtual void Load(const char* p, uint32_t n)
	{
		// the stream views the caller's copy of the payload (not owned: bRealloc false)
		m_s.Init((int)n, p, false);
	}
	virtual bool Step(uint32_t op, uint32_t i, uint32_t pos, uint32_t* consumed, bool* equal, std::string* text,
	                  std::string* err)
	{
		FAutoVariableBase* v = i < m_c.size() ? m_c[i] : NULL;
		if(!v)
		{
			*err = "no variable at this index";
			return false;
		}
		try
		{
			m_s.SetPosition(pos);
			if(op == kOpCompare)
			{
				*equal = v->compare(m_s);
				if(!*equal)
				{
					// the EXE passes the sender's call stacks (empty from a release DLL)
					const std::vector<std::pair<std::string, std::string> > none;
					*text = v->debugDump(none);
				}
			}
			else
				v->loadDelta(m_s);
			*consumed = m_s.GetPosition() - pos;
			return true;
		}
		catch(const std::exception& e)
		{
			*err = e.what();
		}
		catch(...)
		{
			*err = "an exception in the variable's reader";
		}
		return false;
	}

private:
	const std::vector<FAutoVariableBase*>& m_c;
	FMemoryStream m_s;
};

// ---- the test's stand-in objects (VP_SERVER_TEST_SYNC_RECV=1): an archive of six variables of three value types ------
class TestArchive : public FAutoArchive
{
public:
	virtual ~TestArchive() {}
	virtual const std::string* getVariableName(const FAutoVariableBase&) const { return NULL; }
	virtual void setVariableName(const FAutoVariableBase&, const std::string&) const {}
	virtual std::string debugDump(const FAutoVariableBase&) const { return std::string(); }
	virtual std::string stackTraceRemark(const FAutoVariableBase&) const { return std::string(); }
};

volatile LONG s_lTestDesyncs = 0;

// One stand-in variable: 'i' an int (4 bytes), 'v' a vector of ints (u32 count, 4 bytes each), 'b' a bool (1 byte); each
// read through the stream's ReadIt (which throws past the end), as the DLL's readers do. Its compare logs, on a
// difference, a line in VP's format (CvSerialize.cpp CvSyncVarLogDesync) into server.log, marked as the stand-in's.
class TestVar : public FAutoVariableBase
{
public:
	TestVar(const std::string& name, FAutoArchive& owner, char type, int seed)
	    : FAutoVariableBase(name, owner), m_name(name), m_type(type), m_i(0), m_b(false)
	{
		(void)m_libGuard;
		if(type == 'i')
			m_i = seed;
		else if(type == 'b')
			m_b = (seed & 1) != 0;
		else
			for(int j = 0; j <= seed % 3; ++j)
				m_v.push_back(seed * 10 + j);
	}
	virtual ~TestVar() {}
	virtual void load(FDataStream& s) { Read(s, m_i, m_v, m_b); }
	virtual void loadDelta(FDataStream& s) { load(s); }
	virtual void save(FDataStream& s) const
	{
		if(m_type == 'i')
			s.WriteIt(4, &m_i);
		else if(m_type == 'b')
		{
			const char c = m_b ? 1 : 0;
			s.WriteIt(1, &c);
		}
		else
		{
			const uint32_t n = (uint32_t)m_v.size();
			s.WriteIt(4, &n);
			for(size_t j = 0; j < m_v.size(); ++j)
				s.WriteIt(4, &m_v[j]);
		}
	}
	virtual void saveDelta(FDataStream& s) const { save(s); }
	virtual void clearDelta() {}
	virtual bool compare(FDataStream& s) const
	{
		int i = 0;
		std::vector<int> v;
		bool b = false;
		Read(s, i, v, b);
		const bool eq = m_type == 'i' ? i == m_i : m_type == 'b' ? b == m_b : v == m_v;
		if(!eq)
			SrvLog("remote: TEST stand-in variable (VP_SERVER_TEST_SYNC_RECV): [DESYNC_DETECTED - %s] Variable=%s | Turn=0 | "
			       "Player=-1 | Host=NO | Local=%s | Remote=%s",
			       InterlockedIncrement(&s_lTestDesyncs) == 1 ? "FIRST" : "CASCADE", m_name.c_str(), Str(m_i, m_v, m_b).c_str(),
			       Str(i, v, b).c_str());
		return eq;
	}
	virtual void reset() {}
	virtual const std::string& name() const { return m_name; }
	virtual void setStackTraceRemark() {}
	virtual std::string debugDump(const std::vector<std::pair<std::string, std::string> >&) const
	{
		return "TEST stand-in: " + m_name + " local=" + Str(m_i, m_v, m_b);
	}
	virtual std::string toString() const { return Str(m_i, m_v, m_b); }

private:
	// Room for FAutoVariableBase's members that only a non-FINAL_RELEASE or VPDEBUG build of the closed-library
	// replacement has (FAutoVariableBase.h): its constructor, in FireWorks.lib, writes them if the deps folder was built
	// so while the server's view of the base is the FINAL_RELEASE one. Test only; never read.
	char m_libGuard[512];
	std::string m_name;
	char m_type;
	int m_i;
	std::vector<int> m_v;
	bool m_b;

	void Read(FDataStream& s, int& i, std::vector<int>& v, bool& b) const
	{
		if(m_type == 'i')
			s.ReadIt(4, &i);
		else if(m_type == 'b')
		{
			char c = 0;
			s.ReadIt(1, &c);
			b = c != 0;
		}
		else
		{
			uint32_t n = 0;
			s.ReadIt(4, &n);
			v.clear();
			for(uint32_t j = 0; j < n; ++j)
			{
				int e = 0;
				s.ReadIt(4, &e);   // throws past the end: a count the payload does not carry fails here
				v.push_back(e);
			}
		}
	}
	std::string Str(int i, const std::vector<int>& v, bool b) const
	{
		if(m_type == 'i')
			return Fmt("%d", i);
		if(m_type == 'b')
			return b ? "true" : "false";
		std::string s = "{";
		for(size_t j = 0; j < v.size(); ++j)
			s += Fmt("%s%d", j ? "," : "", v[j]);
		return s + "}";
	}
};

const char kTestTypes[] = "ivbivb";   // proxy/tests/sync/test_sync_recv.py TYPES
struct TestObject
{
	char dummy[64];   // what the handle points at; never used as an object (the hooks check for it first)
	TestArchive* archive;
};
TestObject s_test[4];
volatile LONG s_lTestMade = 0;

TestArchive* TestArchiveFor(const void* self)
{
	if(!s_lTestMade)
		return NULL;
	for(int k = 0; k < 4; ++k)
		if(self == static_cast<const void*>(&s_test[k]))
			return s_test[k].archive;
	return NULL;
}

const char* ClassOf(Kind k)
{
	switch(k)
	{
	case kUnit: return "CvUnit";
	case kPlot: return "CvPlot";
	case kCity: return "CvCity";
	case kPlayer: return "CvPlayer";
	}
	return "?";
}

// The receive half's body for one call of GetSyncArchive's method id. archive: the object's archive (NULL: read it
// only when needed, through get).
bool Recv(Kind k, const void* self, FAutoArchive& (*get)(const void*), vpipc::Reader& args, vpipc::Writer& ret)
{
	RecvRequest q;
	std::string why;
	if(!DecodeRecvRequest(args, q, &why))
		StopRecv(Fmt("the proxy's sync archive request for the %s object %p does not hold what the wire says: %s",
		             KindName(k), self, why.c_str()));
	if(q.op == kOpStop)
		StopRecv(q.reason.empty() ? std::string("the proxy ended the sync check (no reason given)") : q.reason);
	if(!On())
	{
		if(InterlockedExchange(&s_lRecvOffReported, 1) == 0)
			SrvLog("remote: multiplayer: sync check receive is off (server.cfg mp_sync_send=0): the proxy ends the game with "
			       "R2's stop as before (ticket 5439)");
		if(q.op != kOpInfo)
			StopRecv(Fmt("a sync check %s for the %s with the receive switch off (server.cfg mp_sync_send=0)", OpName(q.op),
			             KindName(k)));
		EncodeRecvInfo(ret, false, NULL);
		return true;
	}
	if(InterlockedExchange(&s_lRecvOnReported, 1) == 0)
		SrvRemote::Report("multiplayer: sync check receive served (server.cfg mp_sync_send=1, ticket 5439): the EXE's "
		                  "GetSyncArchive gets the proxy's archive look-alike; the DLL's own compare and loadDelta run here");
	TestArchive* ta = TestArchiveFor(self);
	const FAutoArchive* pa = ta ? static_cast<const FAutoArchive*>(ta) : &get(self);
	DllVars v(ContentsOf::Get(*pa));
	if(q.op == kOpInfo)
	{
		SrvLog("remote: multiplayer: sync archive info for the %s object %p%s: %u variables (op info on the object's own "
		       "GetSyncArchive method id; ticket 5439)",
		       KindName(k), self, ta ? " (the test's stand-in)" : "", v.Count());
		EncodeRecvInfo(ret, true, &v);
		return true;
	}
	// the payload is copied first: a nested call on the channel (the DLL's compare logging through the engine utility)
	// overwrites the CALL's payload
	std::vector<char> buf(q.p, q.p + q.n);
	v.Load(buf.empty() ? NULL : &buf[0], q.n);
	RecvResult r;
	if(!RunRecv(v, q.op, q.first, buf.empty() ? NULL : &buf[0], q.n, r, &why))
		StopRecv(Fmt("the %s's sync check %s (object %p, %u bytes from variable %u): %s", KindName(k), OpName(q.op), self,
		             q.n, q.first, why.c_str()));
	if(r.status == kRecvDifferentList)
		SrvLog("remote: multiplayer: sync check %s for the %s object %p: variable index %u is past this list's %u variables: "
		       "a different list (the proxy ends the game with R2's message; ticket 5439)",
		       OpName(q.op), KindName(k), self, r.badIndex, r.n);
	else if(q.op == kOpCompare)
	{
		unsigned nDiff = 0;
		for(size_t i = 0; i < r.entries.size(); ++i)
		{
			if(r.entries[i].equal)
				continue;
			++nDiff;
			if(InterlockedIncrement(&s_lDiffLines) <= 200)
				SrvLog("remote: multiplayer: sync check: the %s object %p differs in %s (variable %u): %.300s (the first 200 "
				       "lines; ticket 5439)",
				       KindName(k), self, v.Name(r.entries[i].index).c_str(), r.entries[i].index, r.entries[i].text.c_str());
		}
		if(InterlockedExchange(&s_lFirstCompare[k], 1) == 0)
			SrvLog("remote: multiplayer: sync check compare: the first for the %s (object %p): %u entries, %u differing "
			       "(ticket 5439)",
			       KindName(k), self, (unsigned)r.entries.size(), nDiff);
	}
	else if(InterlockedIncrement(&s_lApplyLines) <= 50)
		SrvLog("remote: multiplayer: sync check apply for the %s object %p: %u entries, the sender's values written by the "
		       "variables' own loadDelta (the first 50 lines; ticket 5439)",
		       KindName(k), self, (unsigned)r.entries.size());
	EncodeRecvReply(ret, q.op, r);
	return true;
}

FAutoArchive& GetCity(const void* p) { return static_cast<ICvCity1*>(const_cast<void*>(p))->GetSyncArchive(); }
FAutoArchive& GetPlayer(const void* p) { return static_cast<ICvPlayer3*>(const_cast<void*>(p))->GetSyncArchive(); }
FAutoArchive& GetPlot(const void* p) { return static_cast<ICvPlot1*>(const_cast<void*>(p))->GetSyncArchive(); }
FAutoArchive& GetUnit(const void* p) { return static_cast<ICvUnit2*>(const_cast<void*>(p))->GetSyncArchive(); }

// The test trigger's objects: registered once; their handles and recorded payloads go to the EXE in one line
void MakeTestObjects(ICvEngineUtility1* eu)
{
	if(InterlockedExchange(&s_lTestMade, 1) != 0)
		return;
	const uint32_t kinds[4] = {kT_ICvCity1, kT_ICvPlayer3, kT_ICvPlot1, kT_ICvUnit2};
	const Kind order[4] = {kCity, kPlayer, kPlot, kUnit};
	std::string line = Fmt("VP64TEST sync-recv n=%u", (unsigned)(sizeof(kTestTypes) - 1));
	for(int x = 0; x < 4; ++x)
	{
		const Kind k = order[x];
		TestArchive* a = new TestArchive();
		for(uint32_t i = 0; i + 1 < sizeof(kTestTypes); ++i)
			new TestVar(Fmt("%s::m_test%u_%c", ClassOf(k), i, kTestTypes[i]), *a, kTestTypes[i], (int)(1000 + 7 * i + k));
		s_test[x].archive = a;
		const vpipc::Handle h = SrvRt::Register(&s_test[x], kinds[x]);
		// the recorded payload: count, then (index, value) for every variable, from the variables' own save
		FMemoryStream ms;
		const std::vector<FAutoVariableBase*>& c = ContentsOf::Get(*a);
		const uint32_t n = (uint32_t)c.size();
		ms.WriteIt(4, &n);
		for(uint32_t i = 0; i < n; ++i)
		{
			ms.WriteIt(4, &i);
			c[i]->save(ms);
		}
		const char* p = ms.*(BufOf::Start());
		const uint32_t len = ms.GetEOF();
		std::string hex;
		for(uint32_t i = 0; i < len; ++i)
			hex += Fmt("%02X", (unsigned)(uint8_t)p[i]);
		line += Fmt(" %s=0x%X:%d:%s", KindName(k), h.type, h.id, hex.c_str());
	}
	SrvRemote::Report("TEST (VP_SERVER_TEST_SYNC_RECV=1): four stand-in objects registered with their stand-in archives "
	                  "(%u variables each); their handles and recorded payloads go to the EXE (ticket 5439)",
	                  (unsigned)(sizeof(kTestTypes) - 1));
	eu->netMessageDebugLog(line);
}
}  // namespace

// ---- test only ---------------------------------------------------------------------------------------------------
namespace
{
void Fill(FMemoryStream& ms, uint32_t n, uint32_t seed)
{
	std::vector<char> b(n);
	for(uint32_t i = 0; i < n; ++i)
		b[i] = (char)Pattern(i, seed);
	if(n)
		ms.WriteIt(n, &b[0]);
}

void SendThrough(ICvEngineUtility1* eu, Kind k, int player, int a, int b, uint32_t n, uint32_t seed, const CallStacks& cs)
{
	FMemoryStream ms;
	Fill(ms, n, seed);
	switch(k)
	{
	case kUnit: eu->sendUnitSyncCheck((PlayerTypes)player, a, ms, cs); break;
	case kPlot: eu->sendPlotSyncCheck((PlayerTypes)player, (short)a, (short)b, ms, cs); break;
	case kCity: eu->sendCitySyncCheck((PlayerTypes)player, a, ms, cs); break;
	case kPlayer: eu->sendPlayerSyncCheck((PlayerTypes)player, ms, cs); break;
	}
}
}  // namespace

void MaybeTest(ICvEngineUtility1* eu, vpipc::Handle h)
{
	static volatile LONG s_lDone = 0;
	if(InterlockedExchange(&s_lDone, 1) != 0 || !eu)
		return;
	char v[32] = {0};
	if(GetEnvironmentVariableA("VP_SERVER_TEST_SYNC_RECV", v, sizeof(v)) && strcmp(v, "1") == 0)
		MakeTestObjects(eu);   // ticket 5439: proxy/tests/sync/test_sync_recv.py
	v[0] = 0;
	if(!GetEnvironmentVariableA("VP_SERVER_TEST_SYNC_SEND", v, sizeof(v)))
		return;
	const std::string c = v;
	SrvRemote::Report("TEST (VP_SERVER_TEST_SYNC_SEND=%s): the sync check sends of the test trigger, in the DLL's "
	                  "Destroy of the old engine utility (ticket 5438; server.cfg mp_sync_send %d)", v, On() ? 1 : 0);
	if(c == "all")
	{
		// proxy/tests/sync/test_sync_send.py ALL, in this order
		CallStacks none, two;
		two.push_back(std::make_pair(std::string("CvPlayer::m_iGold"), std::string("stack0")));
		two.push_back(std::make_pair(std::string("CvPlayer::m_iScore"), std::string("stack1")));
		SendThrough(eu, kPlayer, 3, 0, 0, 37, 1, none);
		SendThrough(eu, kCity, 1, 8193, 0, 1, 2, none);
		SendThrough(eu, kUnit, 2, 16385, 0, 300, 3, none);
		SendThrough(eu, kPlot, 0, 12, 34, 4, 4, none);
		SendThrough(eu, kPlayer, 5, 0, 0, 16, 5, two);
		SendThrough(eu, kCity, 1, 7, 0, kMaxBytes, 6, none);
		SrvRemote::Report("TEST (VP_SERVER_TEST_SYNC_SEND=all): 6 sync checks handed to the DLL-facing sends");
	}
	else if(c == "empty")
		SendThrough(eu, kPlayer, 3, 0, 0, 0, 1, CallStacks());
	else if(c == "big")
		SendThrough(eu, kUnit, 2, 9, 0, kMaxBytes + 1, 7, CallStacks());
	else if(c == "missing" || c == "malformed")
	{
		if(!On())
		{
			SrvRemote::Report("TEST (VP_SERVER_TEST_SYNC_SEND=%s): needs server.cfg mp_sync_send=1; nothing sent", v);
			return;
		}
		std::vector<char> b(8);
		for(uint32_t i = 0; i < 8; ++i)
			b[i] = (char)Pattern(i, 8);
		if(c == "missing")
		{
			// an engine object the proxy never registered (an id far above any it handed out)
			vpipc::Handle bad = h;
			bad.id = 0x7FFF;
			Cross(kCity, bad, 1, 8193, 0, &b[0], 8, CallStacks(), 0);
		}
		else
			Cross(kPlayer, h, 3, 0, 0, &b[0], 8, CallStacks(), 2);
	}
	else
		SrvRemote::Report("TEST (VP_SERVER_TEST_SYNC_SEND=%s): unknown case; nothing sent", v);
}
#endif
}  // namespace SrvRemoteSync

#ifndef SRV_SYNC_SEND_OFFLINE
// Ticket 5439: the server's side of the EXE's four GetSyncArchive (the generator names them by the newest interface of
// each chain and finds them by name, as the proxy's ProxyHook_ of 5367): the generated dispatch resolved the object from
// the handle; the operation word and the payload follow in args (srv_remote_sync.h, "the receive half"). Before this
// ticket they were the generated loud defaults (not implemented), which the proxy never reached (it stopped first).
bool ServerHook_ICvCity1_GetSyncArchive(ICvCity1* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)ch;
	return SrvRemoteSync::Recv(SrvRemoteSync::kCity, self, &SrvRemoteSync::GetCity, args, ret);
}

bool ServerHook_ICvPlayer3_GetSyncArchive(ICvPlayer3* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)ch;
	return SrvRemoteSync::Recv(SrvRemoteSync::kPlayer, self, &SrvRemoteSync::GetPlayer, args, ret);
}

bool ServerHook_ICvPlot1_GetSyncArchive(ICvPlot1* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)ch;
	return SrvRemoteSync::Recv(SrvRemoteSync::kPlot, self, &SrvRemoteSync::GetPlot, args, ret);
}

bool ServerHook_ICvUnit2_GetSyncArchive(ICvUnit2* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)ch;
	return SrvRemoteSync::Recv(SrvRemoteSync::kUnit, self, &SrvRemoteSync::GetUnit, args, ret);
}
#endif
