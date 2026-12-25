// proxy_sync_archive.cpp - the hand-written proxy hooks of the four GetSyncArchive() of ICvCity1, ICvPlayer1, ICvPlot1
// and ICvUnit1 (generated for the newest interface of each chain: ICvCity1, ICvPlayer3, ICvPlot1, ICvUnit2) and, since
// ticket 5439 (epic 5393 T7b), R1's receive half (form A) behind server.cfg mp_sync_send. What and why:
// proxy_sync_archive.h; the design: upstream knowledge base research/07-architecture-decisions/design-2026-12-08-mp-real-sync-checks.md 3.1, 3.3.
//
// Ticket 5367 (K68, fork #68; D118, D223) made the four end the game on the first call (R2, ProxyRtInt::MixedLobbyStop):
// the EXE calls them only on the receive half of the out-of-sync check, and its compare reads the archive's variable
// list at each index of the peer's message with no bound check (research/03-dll-engine-boundary/
// sync-archives-multiplayer.md 1, 3.1, 5); a zeroed or empty archive crashes. With the switch off (the default) that
// stop is unchanged: the server answers the info operation with kOff and the hook calls MixedLobbyStop as before. With
// the switch on the hook returns a real archive look-alike (form A). R2's stop moves to T6a's lobby check and the
// sentinel only once T6a-3 (ticket 5437) is in (R1 note 3.5): until then the switch stays off in every build of record.
//
// VP_SYNC_ARCHIVE_OFFLINE: the core only (no runtime, no DLL header), for proxy/tests/sync/sync_recv_unit.cpp.
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef VP_SYNC_ARCHIVE_OFFLINE
#include "proxy_rt_internal.h"
#include "vp_ids.gen.h"
#include "proxy_ifaces.gen.h"
#endif
#include "proxy_sync_archive.h"
#include "vpipc/marshal.h"

#include <windows.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace ProxySyncArchive
{
// One prediction cache: the server's answer for the message being read and where the EXE must ask next
struct Cache
{
	bool active;
	FDataStream* stream;
	uint32_t nextPos;   // the stream position of the next element call (after the value and the next index)
	uint32_t end;       // the stream position of the payload's end when the answer was asked
	size_t cursor;
	Reply reply;
	Cache() : active(false), stream(NULL), nextPos(0), end(0), cursor(0) {}
};

class KindState
{
public:
	Kind kind;
	bool made;
	uint32_t n;
	std::vector<std::string> names;
	Element** storage;
	Element* sentinel;
	Archive archive;
	vpipc::Handle current;
	bool hasCurrent;
	DWORD thread;
	Cache cmp, app;
	KindState() : kind(kUnit), made(false), n(0), storage(NULL), sentinel(NULL), hasCurrent(false), thread(0)
	{
		current.type = 0;
		current.id = 0;
	}
};

namespace
{
Backend g_b;
KindState g_ks[4];
Stats g_stats;
volatile LONG g_slotSeen[16];
volatile LONG g_brokenLogged = 0;
volatile LONG g_dumpLogged = 0;

struct Section
{
	CRITICAL_SECTION cs;
	Section() { InitializeCriticalSection(&cs); }
	~Section() { DeleteCriticalSection(&cs); }
} g_lock;

struct Lock
{
	Lock() { EnterCriticalSection(&g_lock.cs); }
	~Lock() { LeaveCriticalSection(&g_lock.cs); }
};

void Log(const char* fmt, ...)
{
	if (!g_b.log) return;
	char line[1024];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf_s(line, sizeof(line), _TRUNCATE, fmt, ap);
	va_end(ap);
	g_b.log(line);
}

std::string Fmt(const char* fmt, ...)
{
	char line[800];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf_s(line, sizeof(line), _TRUNCATE, fmt, ap);
	va_end(ap);
	return line;
}

const char* const kSlotNames[13] = {"Element::~Element", "Element::load", "Element::save", "Element::saveDelta",
                                    "Element::clearDelta", "Element::reset", "Element::setStackTraceRemark",
                                    "Element::toString", "Archive::~Archive", "Archive::getVariableName",
                                    "Archive::setVariableName", "Archive::debugDump", "Archive::stackTraceRemark"};

// A slot the EXE's receive path does not call (sync-archives-multiplayer.md 3.2): the safe value, one LOUD line per slot
void SlotLoud(int id)
{
	if (id < 0 || id >= 13 || InterlockedExchange(&g_slotSeen[id], 1) != 0) return;
	InterlockedIncrement(&g_stats.loudSlots);
	Log("multiplayer: LOUD: the sync archive look-alike's %s was called; the EXE's receive path calls only compare, "
	    "loadDelta, name and debugDump (sync-archives-multiplayer.md 3.2): answered the safe value (logged once per slot; "
	    "ticket 5439)",
	    kSlotNames[id]);
}

__declspec(noreturn) void Generic(const KindState& ks, const std::string& why)
{
	g_b.stopGeneric(ks.kind, ks.current, why.c_str());
	for (;;) Sleep(INFINITE);   // a product stop never returns; nothing goes back to the EXE's compare
}

__declspec(noreturn) void SentinelStop(const KindState& ks, const std::string& why)
{
	g_b.stopSentinel(ks.kind, ks.current, why.c_str());
	for (;;) Sleep(INFINITE);
}

// The sentinel was called: the index the EXE read is the 4 bytes before the stream's position (it read the index, then
// called the element); read back for the reason.
__declspec(noreturn) void SentinelCalled(const KindState& ks, FDataStream* s, const char* what)
{
	std::string idx = "an index";
	if (s)
	{
		const uint32_t pos = g_b.position(s);
		if (pos >= 4)
		{
			uint32_t v = 0;
			g_b.setPosition(s, pos - 4);
			g_b.read(s, 4, &v);
			idx = Fmt("index %u", v);
		}
	}
	SentinelStop(ks, Fmt("a sync check's variable %s is past this build's %u variables of the %s: the other machine runs a "
	                     "different Vox Populi version or patch build (the sentinel's %s)",
	                     idx.c_str(), ks.n, KindName(ks.kind), what));
}

void CheckCaller(const KindState& ks, const char* what)
{
	if (!ks.hasCurrent)
		Generic(ks, Fmt("the %s's sync archive look-alike: an element's %s was called with no current object (an EXE "
		                "path the design did not foresee)",
		                KindName(ks.kind), what));
	const DWORD t = GetCurrentThreadId();
	if (t != ks.thread)
		Generic(ks, Fmt("the %s's sync archive look-alike: an element's %s was called from another thread (%lu) than "
		                "the GetSyncArchive before it (%lu): an EXE path the design did not foresee",
		                KindName(ks.kind), what, (unsigned long)t, (unsigned long)ks.thread));
}

// A fresh answer from the server for the rest of the stream from position pos, first entry idx
void Fresh(KindState& ks, Cache& c, Op op, uint32_t idx, FDataStream* s, uint32_t pos)
{
	const char* what = op == kOpCompare ? "compare" : "apply";
	const uint32_t n = g_b.sizeLeft(s);
	if (n == 0)
		Generic(ks, Fmt("the %s's sync check %s: no byte left in the EXE's stream for variable %u", KindName(ks.kind), what,
		                idx));
	if (n > kMaxBytes)
		Generic(ks, Fmt("the %s's sync check %s: %u bytes left in the EXE's stream, over the limit of %u bytes",
		                KindName(ks.kind), what, n, kMaxBytes));
	std::vector<char> buf(n);
	g_b.read(s, n, &buf[0]);
	g_b.setPosition(s, pos);
	Reply r;
	InterlockedIncrement(op == kOpCompare ? &g_stats.compares : &g_stats.applies);
	if (!g_b.call(ks.kind, ks.current, op, idx, &buf[0], n, r))
		Generic(ks, Fmt("the %s's sync check %s (variable %u, %u bytes) did not come back from the server",
		                KindName(ks.kind), what, idx, n));
	if (r.status == kDifferentList)
		SentinelStop(ks, Fmt("a sync check's variable index %u is past this build's %u variables of the %s (the server's "
		                     "%s answer: a different list): the other machine runs a different Vox Populi version or "
		                     "patch build",
		                     r.badIndex, r.n, KindName(ks.kind), what));
	if (r.status != kOk)
		Generic(ks, Fmt("the %s's sync check %s: the server answered status %u", KindName(ks.kind), what, r.status));
	const std::string bad = CheckReply(r, idx, n, ks.n);
	if (!bad.empty())
		Generic(ks, Fmt("the %s's sync check %s: the server's answer does not fit the payload: %s", KindName(ks.kind), what,
		                bad.c_str()));
	c.active = true;
	c.stream = s;
	c.cursor = 0;
	c.nextPos = pos;
	c.end = pos + n;
	c.reply.entries.swap(r.entries);
	c.reply.status = r.status;
}

void Broken(KindState& ks, Cache& c, Op op, uint32_t idx, uint32_t pos)
{
	InterlockedIncrement(&g_stats.broken);
	const bool past = c.cursor >= c.reply.entries.size();
	const uint32_t want = past ? 0 : c.reply.entries[c.cursor].index;
	if (InterlockedIncrement(&g_brokenLogged) <= 20)
		Log("multiplayer: LOUD: the %s's sync check %s prediction broke: the EXE asked variable %u at stream position %u, "
		    "the cached answer expected %s %u at %u: the answer dropped, the server asked again from here (form B, a "
		    "pull per element, is ticket T7c's; logged 20 times at most; ticket 5439)",
		    KindName(ks.kind), op == kOpCompare ? "compare" : "apply", idx, pos,
		    past ? "no more entries after entry" : "variable", past ? (uint32_t)c.cursor : want, c.nextPos);
	c.active = false;
}

// One element call of a message: answered from the cache, else from a fresh answer
const Entry& Answer(KindState& ks, Cache& c, Op op, uint32_t idx, FDataStream* s)
{
	const uint32_t pos = g_b.position(s);
	bool hit = false;
	if (c.active && c.stream == s)
	{
		if (c.cursor < c.reply.entries.size() && c.reply.entries[c.cursor].index == idx && pos == c.nextPos)
			hit = true;
		else
			Broken(ks, c, op, idx, pos);
	}
	if (!hit) Fresh(ks, c, op, idx, s, pos);
	const Entry& e = c.reply.entries[c.cursor];
	// never past the payload's end (CheckReply holds, and the position is the predicted one): a skip past the end
	// throws in the EXE
	if (pos > c.end || e.consumed > c.end - pos)
		Generic(ks, Fmt("the %s's sync check: variable %u's %u bytes at position %u would pass the payload's end %u",
		                KindName(ks.kind), idx, e.consumed, pos, c.end));
	if (e.consumed) g_b.skip(s, e.consumed);
	c.nextPos = pos + e.consumed + 4;
	++c.cursor;
	InterlockedIncrement(&g_stats.answered);
	return e;
}

void Make(KindState& ks, Kind k, const std::vector<std::string>& names)
{
	ks.kind = k;
	ks.n = (uint32_t)names.size();
	ks.names = names;
	ks.storage = new Element*[ks.n + kPadding];
	for (uint32_t i = 0; i < ks.n; ++i) ks.storage[i] = new Element(&ks, (int32_t)i);
	ks.sentinel = new Element(&ks, -1);
	for (uint32_t i = ks.n; i < ks.n + kPadding; ++i) ks.storage[i] = ks.sentinel;
	ks.archive.m_alloc = 0;
	ks.archive.m_first = ks.storage;
	ks.archive.m_last = ks.storage + ks.n;
	ks.archive.m_end = ks.storage + ks.n + kPadding;
	ks.made = true;
	Log("multiplayer: the %s's sync archive look-alike: %u variables (the server's list), %u sentinel entries behind them; "
	    "the EXE's compare and apply are answered once per message (form A, server.cfg mp_sync_send=1; ticket 5439)",
	    KindName(k), ks.n, kPadding);
}
}  // namespace

const char* KindName(Kind k)
{
	switch (k)
	{
	case kUnit: return "unit";
	case kPlot: return "plot";
	case kCity: return "city";
	case kPlayer: return "player";
	}
	return "?";
}

void SetBackend(const Backend& b) { g_b = b; }

// ---- the wire ----------------------------------------------------------------------------------------------------
void EncodeRequest(vpipc::Writer& w, Op op, uint32_t first, const char* p, uint32_t n)
{
	w.u32(kMagic);
	w.u32((uint32_t)op);
	if (op == kOpCompare || op == kOpApply)
	{
		w.u32(first);
		w.bytes(p, n);
	}
	else if (op == kOpStop)
		w.str(p ? p : "", p ? n : 0);
}

bool DecodeInfo(vpipc::Reader& r, Info& out)
{
	out = Info();
	const uint32_t st = r.u32();
	if (!r.ok()) return false;
	out.status = st;
	if (st == kOff) return r.remaining() == 0;
	if (st != kOk) return false;
	const uint32_t n = r.u32();
	if (!r.ok() || n > kMaxVars || n > r.remaining() / 4) return false;
	out.names.reserve(n);
	for (uint32_t i = 0; i < n; ++i)
	{
		uint32_t len = 0;
		const char* s = r.cstr(&len);
		if (!r.ok() || !s) return false;
		out.names.push_back(std::string(s, len));
	}
	return r.ok() && r.remaining() == 0;
}

bool DecodeReply(Op op, vpipc::Reader& r, Reply& out)
{
	out = Reply();
	out.status = r.u32();
	if (!r.ok()) return false;
	if (out.status == kDifferentList)
	{
		out.badIndex = r.u32();
		out.n = r.u32();
		return r.ok() && r.remaining() == 0;
	}
	if (out.status != kOk || (op != kOpCompare && op != kOpApply)) return false;
	const uint32_t count = r.u32();
	const uint32_t per = op == kOpCompare ? 12u : 8u;
	if (!r.ok() || count > kMaxBytes || count > r.remaining() / per) return false;
	out.entries.resize(count);
	for (uint32_t i = 0; i < count; ++i)
	{
		Entry& e = out.entries[i];
		e.index = r.u32();
		e.consumed = r.u32();
		if (op == kOpCompare)
		{
			e.equal = r.u32() != 0;
			if (!e.equal)
			{
				uint32_t len = 0;
				const char* s = r.cstr(&len);
				if (!s) return false;
				e.text.assign(s, len);
			}
		}
		if (!r.ok()) return false;
	}
	return r.ok() && r.remaining() == 0;
}

std::string CheckReply(const Reply& r, uint32_t first, uint32_t n, uint32_t nVars)
{
	if (r.entries.empty()) return "an answer without entries";
	if (r.entries[0].index != first) return Fmt("the answer's first variable is %u, the element's %u", r.entries[0].index, first);
	unsigned long long total = 0;
	for (size_t i = 0; i < r.entries.size(); ++i)
	{
		if (r.entries[i].index >= nVars)
			return Fmt("entry %u's variable %u is not below this list's %u", (unsigned)i, r.entries[i].index, nVars);
		total += r.entries[i].consumed + (i ? 4u : 0u);
	}
	if (total != n) return Fmt("the entries cover %llu bytes of the payload's %u", total, n);
	return std::string();
}

// ---- the look-alikes ---------------------------------------------------------------------------------------------
Element::Element(KindState* ks, int32_t index) : m_ks(ks), m_index(index) {}
Element::~Element() { SlotLoud(0); }

void Element::load(FDataStream&) { SlotLoud(1); }

void Element::loadDelta(FDataStream& loadFrom)
{
	Lock l;
	KindState& ks = *m_ks;
	if (m_index < 0) SentinelCalled(ks, &loadFrom, "loadDelta");
	CheckCaller(ks, "loadDelta");
	Answer(ks, ks.app, kOpApply, (uint32_t)m_index, &loadFrom);
}

void Element::save(FDataStream&) const { SlotLoud(2); }
void Element::saveDelta(FDataStream&) const { SlotLoud(3); }
void Element::clearDelta() { SlotLoud(4); }

bool Element::compare(FDataStream& otherValue) const
{
	Lock l;
	KindState& ks = *m_ks;
	if (m_index < 0) SentinelCalled(ks, &otherValue, "compare");
	CheckCaller(ks, "compare");
	return Answer(ks, ks.cmp, kOpCompare, (uint32_t)m_index, &otherValue).equal;
}

void Element::reset() { SlotLoud(5); }

const std::string& Element::name() const
{
	if (m_index < 0) SentinelCalled(*m_ks, NULL, "name");
	return m_ks->names[(size_t)m_index];
}

void Element::setStackTraceRemark() { SlotLoud(6); }

std::string Element::debugDump(const CallStacks&) const
{
	Lock l;
	KindState& ks = *m_ks;
	if (m_index < 0) SentinelCalled(ks, NULL, "debugDump");
	const std::vector<Entry>& e = ks.cmp.reply.entries;
	for (size_t i = 0; i < e.size(); ++i)
		if (e[i].index == (uint32_t)m_index && !e[i].equal) return e[i].text;
	if (InterlockedIncrement(&g_dumpLogged) <= 20)
		Log("multiplayer: LOUD: debugDump of the %s's variable %d (%s), which the last compare did not report different: "
		    "answered \"\" (logged 20 times at most; ticket 5439)",
		    KindName(ks.kind), (int)m_index, ks.names[(size_t)m_index].c_str());
	return std::string();
}

std::string Element::toString() const
{
	SlotLoud(7);
	return std::string();
}

Archive::Archive() : m_alloc(0), m_first(NULL), m_last(NULL), m_end(NULL) {}
Archive::~Archive() { SlotLoud(8); }

const std::string* Archive::getVariableName(const Element&) const
{
	SlotLoud(9);
	return NULL;   // as VP's CvSyncArchive
}

void Archive::setVariableName(const Element&, const std::string&) const { SlotLoud(10); }

std::string Archive::debugDump(const Element&) const
{
	SlotLoud(11);
	return std::string();
}

std::string Archive::stackTraceRemark(const Element&) const
{
	SlotLoud(12);
	return std::string();
}

// The layout of FAutoArchive.h on x86 with the VC9 headers (proxy_sync_archive.h; the EXE reads the word at +8)
#if defined(_M_IX86) && defined(_CPPLIB_VER) && _CPPLIB_VER == 505
static_assert(sizeof(Archive) == 32, "Archive: FAutoArchive's 32 bytes on x86 (VC9)");
static_assert(offsetof(Archive, m_alloc) == 4 && offsetof(Archive, m_first) == 8 && offsetof(Archive, m_last) == 12 &&
                  offsetof(Archive, m_end) == 16 && offsetof(Archive, m_deltas) == 20,
              "Archive: the vector's words at +4..+0x13 (first at +8), the set at +0x14");
#endif

// ---- the hook's body ---------------------------------------------------------------------------------------------
Archive* Open(Kind k, vpipc::Handle h)
{
	if (k != kUnit && k != kPlot && k != kCity && k != kPlayer) k = kUnit;   // the hooks pass one of the four
	Lock l;
	InterlockedIncrement(&g_stats.opens);
	KindState& ks = g_ks[k];
	ks.kind = k;
	if (!ks.made)
	{
		Info inf;
		InterlockedIncrement(&g_stats.infos);
		const bool ok = g_b.info && g_b.info(k, h, inf);
		if (!ok || inf.status != kOk)
		{
			g_b.stopOff(k, h);   // R2's stop exactly as 5367: the switch is off (or the server is older)
			for (;;) Sleep(INFINITE);
		}
		Make(ks, k, inf.names);
	}
	ks.current = h;
	ks.hasCurrent = true;
	ks.thread = GetCurrentThreadId();
	ks.cmp = Cache();
	ks.app = Cache();
	return &ks.archive;
}

Stats GetStats()
{
	Lock l;
	return g_stats;
}

uint32_t VarCount(Kind k) { return g_ks[k].made ? g_ks[k].n : 0; }
Element* const* Storage(Kind k) { return g_ks[k].storage; }
const Element* Sentinel(Kind k) { return g_ks[k].sentinel; }
Archive* ArchiveOf(Kind k) { return &g_ks[k].archive; }

void ResetForTest()
{
	Lock l;
	for (int k = 0; k < 4; ++k)
	{
		KindState& ks = g_ks[k];
		if (ks.storage)
		{
			for (uint32_t i = 0; i < ks.n; ++i) ::operator delete(static_cast<void*>(ks.storage[i]));
			::operator delete(static_cast<void*>(ks.sentinel));
			delete[] ks.storage;
		}
		ks.made = false;
		ks.n = 0;
		ks.names.clear();
		ks.storage = NULL;
		ks.sentinel = NULL;
		ks.archive.m_first = ks.archive.m_last = ks.archive.m_end = NULL;
		ks.hasCurrent = false;
		ks.thread = 0;
		ks.cmp = Cache();
		ks.app = Cache();
	}
	memset(&g_stats, 0, sizeof(g_stats));
	for (int i = 0; i < 16; ++i) g_slotSeen[i] = 0;
	g_brokenLogged = 0;
	g_dumpLogged = 0;
}
}  // namespace ProxySyncArchive

#ifndef VP_SYNC_ARCHIVE_OFFLINE
// ================================================================================================= runtime glue
namespace
{
using namespace ProxySyncArchive;

// The look-alike is laid out as FAutoArchive.h says (the header the proxy compiles against; D83)
struct ArchivePeek : FAutoArchive
{
	static void Check()
	{
		static_assert(sizeof(FAutoArchive) == sizeof(Archive), "Archive: the size of FAutoArchive");
		static_assert(offsetof(ArchivePeek, m_contents) == offsetof(Archive, m_alloc),
		              "Archive: the vector where FAutoArchive's m_contents is");
	}
};

uint32_t SSizeLeft(FDataStream* s) { return s->GetSizeLeft(); }
uint32_t SPosition(FDataStream* s) { return s->GetPosition(); }
void SRead(FDataStream* s, uint32_t n, void* buf) { s->ReadIt(n, buf); }
void SSetPosition(FDataStream* s, uint32_t pos) { s->SetPosition(pos); }
void SSkip(FDataStream* s, uint32_t n) { s->Skip(n); }

uint32_t Method(Kind k)
{
	switch (k)
	{
	case kUnit: return kM_ICvUnit2_GetSyncArchive;
	case kPlot: return kM_ICvPlot1_GetSyncArchive;
	case kCity: return kM_ICvCity1_GetSyncArchive;
	case kPlayer: return kM_ICvPlayer3_GetSyncArchive;
	}
	return 0;
}

// The model's key of the EXE's slot (5367's words in vpproxy.log and the report)
const char* Key(Kind k)
{
	switch (k)
	{
	case kUnit: return "ICvUnit1::GetSyncArchive()";
	case kPlot: return "ICvPlot1::GetSyncArchive()";
	case kCity: return "ICvCity1::GetSyncArchive()";
	case kPlayer: return "ICvPlayer1::GetSyncArchive()";
	}
	return "?::GetSyncArchive()";
}

// One operation on the object's own GetSyncArchive method id (the server's ServerHook_*_GetSyncArchive answers it)
bool Request(Kind k, vpipc::Handle h, Op op, uint32_t first, const char* p, uint32_t n, vpipc::Reader& r)
{
	vpipc::Channel& ch = ProxyRt::Chan();
	const uint32_t m = Method(k);
	vpipc::Writer& w = ProxyRt::Begin(ch, m);
	w.handle(h);
	EncodeRequest(w, op, first, p, n);
	return ProxyRt::End(ch, m, r);
}

bool BInfo(Kind k, vpipc::Handle h, Info& out)
{
	vpipc::Reader r;
	if (!Request(k, h, kOpInfo, 0, NULL, 0, r)) return false;
	const bool ok = DecodeInfo(r, out);
	if (!ok)
		ProxyRtInt::LogErrPublic("multiplayer: the server's sync archive info for the %s does not hold what the wire says "
		                         "(ticket 5439)", KindName(k));
	return ok;
}

bool BCall(Kind k, vpipc::Handle h, Op op, uint32_t first, const char* p, uint32_t n, Reply& out)
{
	vpipc::Reader r;
	if (!Request(k, h, op, first, p, n, r)) return false;
	const bool ok = DecodeReply(op, r, out);
	if (!ok)
		ProxyRtInt::LogErrPublic("multiplayer: the server's sync check answer for the %s does not hold what the wire says "
		                         "(ticket 5439)", KindName(k));
	return ok;
}

void BStopOff(Kind k, vpipc::Handle h) { ProxyRtInt::MixedLobbyStop(Key(k), KindName(k), h); }

void BStopSentinel(Kind k, vpipc::Handle h, const char* why)
{
	const std::string key = std::string(Key(k)) + " (" + (why ? why : "") + ")";
	ProxyRtInt::MixedLobbyStop(key.c_str(), KindName(k), h);
}

// The server's generic route (T7a's): the server ends the game with the reason (SrvRemote::ReportAndExit, D118); the
// proxy's failed call then writes the report. If the call comes back at all, R2's stop is the last resort.
void BStopGeneric(Kind k, vpipc::Handle h, const char* why)
{
	ProxyRtInt::LogErrPublic("multiplayer: the %s's sync check cannot be answered: %s; the server ends the game (ticket 5439)",
	                         KindName(k), why ? why : "");
	const std::string reason = why ? why : "";
	vpipc::Reader r;
	Request(k, h, kOpStop, 0, reason.c_str(), (uint32_t)reason.size(), r);
	const std::string key = std::string(Key(k)) + " (the server did not end the game: " + reason + ")";
	ProxyRtInt::MixedLobbyStop(key.c_str(), KindName(k), h);
}

void BLog(const char* line) { ProxyRtInt::Log("%s", line); }

struct Install
{
	Install()
	{
		Backend b;
		b.sizeLeft = SSizeLeft;
		b.position = SPosition;
		b.read = SRead;
		b.setPosition = SSetPosition;
		b.skip = SSkip;
		b.info = BInfo;
		b.call = BCall;
		b.stopOff = BStopOff;
		b.stopSentinel = BStopSentinel;
		b.stopGeneric = BStopGeneric;
		b.log = BLog;
		SetBackend(b);
	}
} g_install;

FAutoArchive& Ref(Archive* a) { return *reinterpret_cast<FAutoArchive*>(a); }
}  // namespace

FAutoArchive& ProxyHook_ICvCity1_GetSyncArchive(Proxy_ICvCity1& self)
{
	return Ref(Open(kCity, self.ProxyHandle()));
}

FAutoArchive& ProxyHook_ICvPlayer3_GetSyncArchive(Proxy_ICvPlayer3& self)
{
	return Ref(Open(kPlayer, self.ProxyHandle()));
}

FAutoArchive& ProxyHook_ICvPlot1_GetSyncArchive(Proxy_ICvPlot1& self)
{
	return Ref(Open(kPlot, self.ProxyHandle()));
}

FAutoArchive& ProxyHook_ICvUnit2_GetSyncArchive(Proxy_ICvUnit2& self)
{
	return Ref(Open(kUnit, self.ProxyHandle()));
}
#endif   // VP_SYNC_ARCHIVE_OFFLINE
