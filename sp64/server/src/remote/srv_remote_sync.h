// srv_remote_sync.h - ticket 5438 (epic 5393 T7a, R1's send half; upstream knowledge base research/07-architecture-decisions/
// design-2026-12-08-mp-real-sync-checks.md 3.2, not in this fork): the server's bodies of the DLL's four sync check sends,
// ICvEngineUtility1::send{Unit,Plot,City,Player}SyncCheck. The DLL's Sync* (CvPlayer.cpp, CvCity.cpp, CvUnit.cpp) writes
// an object's changed variables into an FMemoryStream and calls the send; RemoteEngineUtility (srv_remote_objects.cpp)
// forwards each of the four here. With server.cfg mp_sync_send=1 the body takes the stream's bytes (the GetBuf word,
// m_pStart, and GetEOF), the ids and the call-stack pairs (empty from a release DLL) and crosses to the proxy, which
// calls the EXE's own send with an FMemoryStream look-alike (proxy/src/proxy_sync_send.h, the same wire). With the
// switch off (the default, every build of record until the receive half, T7b, lands with it) Send returns false and the
// caller takes the generated loud default (SrvRt::Unserved), as before this ticket. Every failure ends the game through
// SrvRemote::ReportAndExit (D118: the server's reason, then the proxy's report and popup; D240).
//
// SRV_SYNC_SEND_OFFLINE: the checks and the encoding only (no DLL header, no runtime), for
// server/tests/mp/sync_send/sync_send_server_test.cpp.
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include "vpipc/marshal.h"

class FMemoryStream;
class ICvEngineUtility1;

namespace SrvRemoteSync
{
enum Kind
{
	kUnit = 0,
	kPlot = 1,
	kCity = 2,
	kPlayer = 3
};
const char* KindName(Kind k);   // "unit", "plot", "city", "player"

// The limits (proxy/src/proxy_sync_send.h has the same values; proxy/tests/sync/test_sync_send.py compares them)
const uint32_t kMaxBytes = 1048576u;
const uint32_t kMaxCallStacks = 65536u;

typedef std::vector<std::pair<std::string, std::string> > CallStacks;

// "" when a message with this stream and this many call-stack pairs may cross; otherwise why not (the reason the server
// ends the game with): an empty stream, a size without a buffer, a stream over kMaxBytes, more than kMaxCallStacks pairs.
std::string Refusal(Kind k, const char* buf, uint32_t n, size_t pairs);

// The CALL's arguments after the engine handle (the wire proxy_sync_send.cpp Decode reads): i32 player; unit and city:
// i32 a (the id); plot: i32 a, i32 b (x, y); bytes (u32 length, the bytes); u32 pairs; pairs x (str, str).
void Encode(vpipc::Writer& w, Kind k, int player, int a, int b, const char* buf, uint32_t n, const CallStacks& cs);

// Byte i of the test trigger's stream with seed s (the stand-in test computes the same).
uint8_t Pattern(uint32_t i, uint32_t seed);

// ==================================================================================== the receive half (ticket 5439)
// Ticket 5439 (epic 5393 T7b, R1's receive half, form A; design note 3.1 and 3.3): the server's side of the EXE's
// GetSyncArchive. The proxy (proxy/src/proxy_sync_archive.h, the same wire) hands the EXE an archive look-alike whose
// elements send the rest of a received sync check's payload here once per message; the server runs the DLL's own compare
// (or loadDelta, the apply) of every entry on the object's real archive (CvSyncArchive<T>::getContents(), read through
// FAutoArchive's protected m_contents) and answers per entry. The three roles of the R1 note 3.3 (kRt_SyncInfo,
// kRt_SyncCompare, kRt_SyncApply) ride on the four generated method ids of GetSyncArchive with the object's own handle:
// the generated dispatch resolves the object and calls the hand-written ServerHook_*_GetSyncArchive in
// srv_remote_sync.cpp with the operation word and the payload (no new message id; lead-5393, thread 5439 #39317).
// Wire after the handle: u32 kRecvMagic, u32 op; info: nothing; compare and apply: u32 first index, bytes; stop: str.
// RETURN: info u32 status (kRecvOk / kRecvOff), kRecvOk: u32 N, N x str name; compare: u32 status; kRecvOk: u32 count,
// count x (u32 index, u32 consumed, u32 equal, not equal: str text); kRecvDifferentList: u32 the index, u32 N; apply: the
// same without equal and text. A payload the DLL's reader cannot take (cut short, a value past the end) and every other
// refusal end the game through SrvRemote::ReportAndExit (D118) with the reason; the stop operation (the proxy's own
// refusals) too. With server.cfg mp_sync_send=0 the info answers kRecvOff and the proxy ends the game with R2's stop
// (5367), as before.
const uint32_t kRecvMagic = 0x31525356u;   // "VSR1" (proxy_sync_archive.h kMagic)
enum RecvOp
{
	kOpInfo = 1,
	kOpCompare = 2,
	kOpApply = 3,
	kOpStop = 4
};
enum RecvStatus
{
	kRecvOk = 0,
	kRecvOff = 1,
	kRecvDifferentList = 2
};
const uint32_t kRecvMaxVars = 65536u;   // proxy_sync_archive.h kMaxVars

// An object's variable list as the receive core sees it: the DLL's archive in the server, a stand-in in the tests.
class RecvVars
{
public:
	virtual ~RecvVars() {}
	virtual uint32_t Count() const = 0;
	virtual std::string Name(uint32_t i) const = 0;
	// The message's payload (the caller keeps it alive until the last Step)
	virtual void Load(const char* p, uint32_t n) = 0;
	// Variable i's compare (op kOpCompare: *equal, and *text when not equal) or loadDelta (kOpApply) on the payload at
	// byte pos; *consumed the bytes its reader took. false: the reader failed (*err: why; a read past the end).
	virtual bool Step(uint32_t op, uint32_t i, uint32_t pos, uint32_t* consumed, bool* equal, std::string* text,
	                  std::string* err) = 0;
};

struct RecvEntry
{
	uint32_t index;
	uint32_t consumed;
	bool equal;
	std::string text;
	RecvEntry() : index(0), consumed(0), equal(true) {}
};
struct RecvResult
{
	uint32_t status;     // RecvStatus
	uint32_t badIndex;   // kRecvDifferentList
	uint32_t n;          // kRecvDifferentList: this list's N
	std::vector<RecvEntry> entries;
	RecvResult() : status(kRecvOk), badIndex(0), n(0) {}
};

// Runs every entry of one message: the first value is variable `first`'s, then (u32 index, value) to the end of the n
// bytes. true with status kRecvOk or kRecvDifferentList (an index >= Count(), nothing run after it); false: refused,
// *why says what (a value the reader could not take, 1 to 3 bytes left where an index belongs, an unknown op). The
// entries run before a refusal are not undone (the EXE's own apply is not either).
bool RunRecv(RecvVars& v, uint32_t op, uint32_t first, const char* p, uint32_t n, RecvResult& out, std::string* why);

struct RecvRequest
{
	uint32_t op;
	uint32_t first;
	const uint8_t* p;    // into the CALL's payload: valid until a nested call on the channel
	uint32_t n;
	std::string reason;  // kOpStop
	RecvRequest() : op(0), first(0), p(NULL), n(0) {}
};
// The CALL's arguments after the handle. false: *why (no magic, an unknown op, cut short, bytes left over, over
// kMaxBytes).
bool DecodeRecvRequest(vpipc::Reader& r, RecvRequest& out, std::string* why);
void EncodeRecvInfo(vpipc::Writer& w, bool on, const RecvVars* v);
void EncodeRecvReply(vpipc::Writer& w, uint32_t op, const RecvResult& r);

#ifndef SRV_SYNC_SEND_OFFLINE
// server.cfg mp_sync_send (0 or absent: off), read once.
bool On();
// The body of one send for the engine utility with handle h. false: the switch is off (the caller then takes the
// generated loud default). Otherwise the message crossed and the EXE's send ran, or the game ended (never returns then).
bool Send(Kind k, vpipc::Handle h, int player, int a, int b, FMemoryStream& s, const CallStacks& cs);
// Test only (proxy/tests/sync/test_sync_send.py): with VP_SERVER_TEST_SYNC_SEND=all|empty|big|missing|malformed in the
// environment, once per process, sends the test's sync checks through `eu` (the engine utility the DLL is destroying,
// handle h). Nothing without the variable.
// Ticket 5439, test only (proxy/tests/sync/test_sync_recv.py): with VP_SERVER_TEST_SYNC_RECV=1, once per process,
// registers one stand-in object per kind with a stand-in archive (six variables of three value types; the receive
// hooks answer from it instead of the DLL's) and sends their handles and each archive's recorded payload to the EXE
// through `eu`'s netMessageDebugLog, one line starting "VP64TEST sync-recv". Nothing without the variable.
void MaybeTest(ICvEngineUtility1* eu, vpipc::Handle h);
#endif
}  // namespace SrvRemoteSync
