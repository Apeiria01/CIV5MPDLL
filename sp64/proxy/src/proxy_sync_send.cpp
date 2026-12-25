// proxy_sync_send.cpp - ticket 5438 (epic 5393 T7a, R1's send half; upstream knowledge base research/07-architecture-decisions/
// design-2026-12-08-mp-real-sync-checks.md 3.2, not in this fork): the proxy's hooks of the DLL's four sync check sends and their core.
// What and why: proxy_sync_send.h.
//
// The crossing is the one every other 'post' row of proxy/model/policy-table.tsv takes today (sendChat,
// sendTurnComplete, ...): the server's RemoteEngineUtility makes a nested call (kM_ICvEngineUtility4_send*SyncCheck)
// while the EXE waits in the call that led the DLL to its Sync*, and the generated EngDispatch_ICvEngineUtility4
// resolves the engine object and calls the hooks below. The EXE's send makes no call into the DLL to depth 2 (5380), so
// nothing nests further. A failure is answered with DispatchFail; the server then ends the game through
// SrvRemote::ReportAndExit (D118: the server's reason, the proxy's report and popup, exit code 3).
//
// VP_SYNC_SEND_OFFLINE: the core only (no runtime, no DLL header), for proxy/tests/sync/sync_send_unit.cpp.
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef VP_SYNC_SEND_OFFLINE
#include "proxy_rt_internal.h"
#include "vp_ids.gen.h"
#include "proxy_ifaces.gen.h"
#endif
#include "proxy_sync_send.h"
#include "vpipc/marshal.h"

#include <windows.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace ProxySyncSend
{
namespace
{
volatile LONG s_unexpected = 0;
volatile LONG s_slotsLogged = 0;
volatile LONG s_live = 0;
volatile LONG s_slotSeen[18] = {0};
LogSink s_sink = NULL;

const char* const kSlotNames[18] = {"~FMemoryStream", "ReadIt", "WriteIt", "Skip", "Rewind", "AtEnd", "FastFwd",
                                    "GetBytesUsed", "GetPosition", "SetPosition", "Truncate", "Flush", "GetEOF",
                                    "GetSizeLeft", "CopyToMem", "RaiseException", "Init", "Uninit"};

// A slot the EXE's send does not call (sync-archives-multiplayer.md 3.2): counted; the first call of each slot logged.
void Unexpected(int slot)
{
	InterlockedIncrement(&s_unexpected);
	if (slot < 0 || slot >= 18 || InterlockedExchange(&s_slotSeen[slot], 1) != 0) return;
	InterlockedIncrement(&s_slotsLogged);
	if (!s_sink) return;
	char line[320];
	_snprintf_s(line, sizeof(line), _TRUNCATE,
	            "multiplayer: LOUD: the sync check stream look-alike's %s (+0x%02X) was called; the EXE's send reads only "
	            "GetBuf (+0x14) and GetEOF (+0x30) (sync-archives-multiplayer.md 3.2): answered as a read-only memory "
	            "stream (ticket 5438; logged once per slot)",
	            kSlotNames[slot], slot * 4);
	s_sink(line);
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

const char* ResultText(Result r)
{
	switch (r)
	{
	case kOk: return "sent";
	case kEmpty: return "an empty stream (a sync check always carries its count)";
	case kTooLarge: return "a stream over the limit of 1 MiB";
	case kBadArguments: return "a payload that does not hold what the wire says";
	case kNoEngine: return "no engine object to call";
	}
	return "?";
}

long UnexpectedCalls() { return s_unexpected; }
long UnexpectedSlotsLogged() { return s_slotsLogged; }
long LiveStreams() { return s_live; }
void SetLogSink(LogSink f) { s_sink = f; }

// ---- the look-alike ----------------------------------------------------------------------------------------------
Stream::Stream(const char* data, uint32_t size)
    : m_bEnableCB(false), m_eEndianness(1), m_uiBytesRead(0), m_uiPosition(0), m_pStart(const_cast<char*>(data)),
      m_pData(const_cast<char*>(data)), m_pStop(const_cast<char*>(data) + size),
      m_pEndOfBuffer(const_cast<char*>(data) + size), m_bRealloc(false), m_bReallocMin(false), m_uMemoryPool(0),
      m_uMemoryTag(0)
{
	InterlockedIncrement(&s_live);
}

Stream::~Stream() { InterlockedDecrement(&s_live); }

unsigned int Stream::ReadIt(unsigned int byteCount, void* buffer)
{
	Unexpected(1);
	const unsigned int left = (unsigned int)(m_pStop - m_pData);
	const unsigned int n = byteCount < left ? byteCount : left;
	if (n && buffer) memcpy(buffer, m_pData, n);
	m_pData += n;
	return n;
}

unsigned int Stream::WriteIt(unsigned int, const void*)
{
	Unexpected(2);
	return 0;   // read only: the EXE's send never writes the DLL's stream
}

void Stream::Skip(unsigned int deltaByteCount)
{
	Unexpected(3);
	const unsigned int left = (unsigned int)(m_pStop - m_pData);
	m_pData += deltaByteCount < left ? deltaByteCount : left;
}

void Stream::Rewind()
{
	Unexpected(4);
	m_pData = m_pStart;
}

bool Stream::AtEnd() const
{
	Unexpected(5);
	return m_pData >= m_pStop;
}

void Stream::FastFwd()
{
	Unexpected(6);
	m_pData = m_pStop;
}

unsigned int Stream::GetBytesUsed() const
{
	Unexpected(7);
	return (unsigned int)(m_pStop - m_pStart);
}

unsigned int Stream::GetPosition() const
{
	Unexpected(8);
	return (unsigned int)(m_pData - m_pStart);
}

void Stream::SetPosition(unsigned int position)
{
	Unexpected(9);
	const unsigned int size = (unsigned int)(m_pStop - m_pStart);
	m_pData = m_pStart + (position < size ? position : size);
}

void Stream::Truncate() { Unexpected(10); }
void Stream::Flush() { Unexpected(11); }

unsigned int Stream::GetEOF() const { return (unsigned int)(m_pStop - m_pStart); }

unsigned int Stream::GetSizeLeft() const
{
	Unexpected(13);
	return (unsigned int)(m_pStop - m_pData);
}

void Stream::CopyToMem(void* mem)
{
	Unexpected(14);
	if (mem && m_pStop > m_pStart) memcpy(mem, m_pStart, (size_t)(m_pStop - m_pStart));
}

void Stream::RaiseException(std::exception& kException) const
{
	Unexpected(15);
	throw kException;   // as FDataStream's: the caller asked for the exception
}

void Stream::Init(int, const void*, bool) { Unexpected(16); }
void Stream::Uninit() { Unexpected(17); }

// The layout of FMemoryStream.h on x86 (proxy_sync_send.h; the EXE reads +0x14 and calls +0x30)
#if defined(_M_IX86)
static_assert(sizeof(Stream) == 48, "Stream: FMemoryStream's 48 bytes on x86");
static_assert(offsetof(Stream, m_bEnableCB) == 0x04 && offsetof(Stream, m_eEndianness) == 0x08 &&
                  offsetof(Stream, m_uiBytesRead) == 0x0C && offsetof(Stream, m_uiPosition) == 0x10,
              "Stream: FDataStream's fields");
static_assert(offsetof(Stream, m_pStart) == 0x14 && offsetof(Stream, m_pData) == 0x18 &&
                  offsetof(Stream, m_pStop) == 0x1C && offsetof(Stream, m_pEndOfBuffer) == 0x20 &&
                  offsetof(Stream, m_bRealloc) == 0x24 && offsetof(Stream, m_bReallocMin) == 0x25 &&
                  offsetof(Stream, m_uMemoryPool) == 0x28 && offsetof(Stream, m_uMemoryTag) == 0x2C,
              "Stream: FMemoryStream's fields (m_pStart at +0x14: the EXE's inlined GetBuf)");
#endif

// ---- decode and delivery -----------------------------------------------------------------------------------------
Result Decode(Kind kind, vpipc::Reader& a, Message& m)
{
	m = Message();
	m.kind = kind;
	if (kind != kUnit && kind != kPlot && kind != kCity && kind != kPlayer) return kBadArguments;
	m.player = a.i32();
	if (kind == kUnit || kind == kCity)
		m.id = a.i32();
	else if (kind == kPlot)
	{
		m.x = a.i32();
		m.y = a.i32();
	}
	uint32_t n = 0;
	const uint8_t* p = a.bytes(&n);
	const uint32_t pairs = a.u32();
	if (!a.ok() || pairs > kMaxCallStacks) return kBadArguments;
	if (kind == kPlot && (m.x < SHRT_MIN || m.x > SHRT_MAX || m.y < SHRT_MIN || m.y > SHRT_MAX)) return kBadArguments;
	for (uint32_t i = 0; i < pairs; ++i)
	{
		uint32_t lf = 0, ls = 0;
		const char* f = a.cstr(&lf);
		const char* s = a.cstr(&ls);
		if (!a.ok() || !f || !s)
		{
			m.callStacks.clear();
			return kBadArguments;
		}
		m.callStacks.push_back(std::make_pair(std::string(f, lf), std::string(s, ls)));
	}
	if (a.remaining() != 0)
	{
		m.callStacks.clear();
		return kBadArguments;
	}
	if (n == 0) return kEmpty;
	if (n > kMaxBytes) return kTooLarge;
	m.bytes.assign(reinterpret_cast<const char*>(p), reinterpret_cast<const char*>(p) + n);
	return kOk;
}

Result Deliver(void* exe, const Message& m, ExeSend send)
{
	if (!exe || !send) return kNoEngine;
	if (m.bytes.empty()) return kEmpty;
	if (m.bytes.size() > kMaxBytes) return kTooLarge;
	Stream s(&m.bytes[0], (uint32_t)m.bytes.size());
	send(exe, m, s, m.callStacks);
	return kOk;
}
}  // namespace ProxySyncSend

#ifndef VP_SYNC_SEND_OFFLINE
// ================================================================================================= runtime glue
namespace
{
using namespace ProxySyncSend;

// The look-alike is laid out as FMemoryStream.h says (the header the proxy compiles against; D83)
struct FmsPeek : FMemoryStream
{
	static void Check()
	{
		static_assert(sizeof(FMemoryStream) == sizeof(Stream), "Stream: the size of FMemoryStream");
		static_assert(offsetof(FmsPeek, m_bEnableCB) == offsetof(Stream, m_bEnableCB) &&
		                  offsetof(FmsPeek, m_eEndianness) == offsetof(Stream, m_eEndianness) &&
		                  offsetof(FmsPeek, m_uiBytesRead) == offsetof(Stream, m_uiBytesRead) &&
		                  offsetof(FmsPeek, m_uiPosition) == offsetof(Stream, m_uiPosition),
		              "Stream: FDataStream.h's fields");
		static_assert(offsetof(FmsPeek, m_pStart) == offsetof(Stream, m_pStart) &&
		                  offsetof(FmsPeek, m_pData) == offsetof(Stream, m_pData) &&
		                  offsetof(FmsPeek, m_pStop) == offsetof(Stream, m_pStop) &&
		                  offsetof(FmsPeek, m_pEndOfBuffer) == offsetof(Stream, m_pEndOfBuffer) &&
		                  offsetof(FmsPeek, m_bRealloc) == offsetof(Stream, m_bRealloc) &&
		                  offsetof(FmsPeek, m_bReallocMin) == offsetof(Stream, m_bReallocMin) &&
		                  offsetof(FmsPeek, m_uMemoryPool) == offsetof(Stream, m_uMemoryPool) &&
		                  offsetof(FmsPeek, m_uMemoryTag) == offsetof(Stream, m_uMemoryTag),
		              "Stream: FMemoryStream.h's fields");
	}
};
// The vector the EXE copies (sync-archives-multiplayer.md 3.2: elements of 0x38 bytes, two VC9 std::string)
static_assert(sizeof(std::pair<std::string, std::string>) == 0x38, "a call-stack pair: two VC9 strings, 0x38 bytes");
static_assert(sizeof(CallStacks) == 16, "the VC9 vector: 16 bytes, first and last element words at +4 and +8");

void LogLine(const char* line) { ProxyRtInt::Log("%s", line); }

struct SinkRegister
{
	SinkRegister() { SetLogSink(&LogLine); }
} g_sinkRegister;

// The EXE's own send, called the way the DLL calls it (the methods are not DLLCALL: thiscall)
void ExeCall(void* exe, const Message& m, Stream& s, const CallStacks& v)
{
	ICvEngineUtility1* e = static_cast<ICvEngineUtility1*>(exe);
	FMemoryStream& fs = *reinterpret_cast<FMemoryStream*>(&s);
	switch (m.kind)
	{
	case kUnit: e->sendUnitSyncCheck((PlayerTypes)m.player, m.id, fs, v); break;
	case kPlot: e->sendPlotSyncCheck((PlayerTypes)m.player, (short)m.x, (short)m.y, fs, v); break;
	case kCity: e->sendCitySyncCheck((PlayerTypes)m.player, m.id, fs, v); break;
	case kPlayer: e->sendPlayerSyncCheck((PlayerTypes)m.player, fs, v); break;
	}
}

volatile LONG s_firstOfKind[4] = {0};

bool Serve(Kind kind, ICvEngineUtility1* exe, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	Message m;
	Result r = Decode(kind, args, m);
	if (r == kOk) r = Deliver(exe, m, &ExeCall);
	if (r != kOk)
	{
		char why[256];
		_snprintf_s(why, sizeof(why), _TRUNCATE, "ICvEngineUtility1::send%sSyncCheck: %s (player %d, id %d, x %d, y %d, "
		            "%u bytes, %u call-stack pairs; ticket 5438)",
		            kind == kUnit ? "Unit" : kind == kPlot ? "Plot" : kind == kCity ? "City" : "Player", ResultText(r),
		            (int)m.player, (int)m.id, (int)m.x, (int)m.y, (unsigned)m.bytes.size(), (unsigned)m.callStacks.size());
		ProxyRtInt::LogErrPublic("multiplayer: a sync check refused: %s", why);
		return ProxyRt::DispatchFail(ch, ret, r == kNoEngine ? vpw::kStatusBadHandle : vpw::kStatusBadArguments, why);
	}
	if (InterlockedExchange(&s_firstOfKind[kind], 1) == 0)
		ProxyRtInt::Log("multiplayer: the first %s sync check handed to the EXE's send (player %d, %u bytes, %u call-stack "
		                "pairs): an FMemoryStream look-alike and a VC9 vector, alive for the call only (ticket 5438)",
		                KindName(kind), (int)m.player, (unsigned)m.bytes.size(), (unsigned)m.callStacks.size());
	return true;
}
}  // namespace

// Found by the generator by name (proxy/gen/gen_runtime.py scan_hooks): the engine utility's dispatch of the four sends.
bool EngHook_ICvEngineUtility4_sendUnitSyncCheck(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                                 vpipc::Channel& ch)
{
	return Serve(ProxySyncSend::kUnit, static_cast<ICvEngineUtility1*>(self), args, ret, ch);
}

bool EngHook_ICvEngineUtility4_sendPlotSyncCheck(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                                 vpipc::Channel& ch)
{
	return Serve(ProxySyncSend::kPlot, static_cast<ICvEngineUtility1*>(self), args, ret, ch);
}

bool EngHook_ICvEngineUtility4_sendCitySyncCheck(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                                 vpipc::Channel& ch)
{
	return Serve(ProxySyncSend::kCity, static_cast<ICvEngineUtility1*>(self), args, ret, ch);
}

bool EngHook_ICvEngineUtility4_sendPlayerSyncCheck(ICvEngineUtility4* self, vpipc::Reader& args, vpipc::Writer& ret,
                                                   vpipc::Channel& ch)
{
	return Serve(ProxySyncSend::kPlayer, static_cast<ICvEngineUtility1*>(self), args, ret, ch);
}
#endif   // VP_SYNC_SEND_OFFLINE
