// proxy_sync_archive.h - ticket 5439 (epic 5393 T7b, R1's receive half, form A; upstream knowledge base research/07-architecture-decisions/
// design-2026-12-08-mp-real-sync-checks.md 3.1, 3.3, 3.5, not in this fork): what the proxy hands the EXE for ICvCity1/ICvPlayer1/
// ICvPlot1/ICvUnit1::GetSyncArchive() when another machine's out-of-sync check arrives, behind server.cfg mp_sync_send.
//
// The EXE's receive handler (research/03-dll-engine-boundary/sync-archives-multiplayer.md 3.1, 3.2 [C, 5366 and 5380])
// calls GetSyncArchive() on its copy of the object, then, at once and on the same thread, runs its own compiled
// FAutoArchive code on the returned archive: the compare reads a count and per entry a variable index, takes the archive's
// list (the word at +8) at that index with NO bound check and calls the element's compare (+0x18) on its read stream;
// after any difference it logs each differing element's debugDump (+0x28; the unit handler also asks name(), +0x20) and
// then runs the apply over every entry: the element's loadDelta (+0x08). None of the archive's own virtuals is called.
//
// What the proxy answers (form A, R1 note 3.1):
//  - one archive look-alike per kind (Archive: FAutoArchive's five virtuals, a VC9 vector's words over one shared element
//    list, an empty VC9 set; 32 bytes on x86), made at the first GetSyncArchive of the kind from the server's variable
//    count N and names (the info operation; one round trip per kind and process);
//  - the list's storage holds N + kPadding pointers: entries N .. N + kPadding - 1 point to the kind's SENTINEL element,
//    whose every method ends the game cleanly with R2's message (ProxyRtInt::MixedLobbyStop): an index of another list
//    (another Vox Populi version or patch build) reaches it instead of memory past the list. An index past N + kPadding
//    is still read past the storage, as stock does (no code write can bound it, D228);
//  - an element's compare: at the first element call of a message the rest of the EXE's sized read stream is sent once
//    (GetSizeLeft, ReadIt, SetPosition back) with the element's index (the compare operation); the server runs the DLL's
//    own compare for every entry of it and answers per entry (index, bytes consumed, equal, and the debugDump text of a
//    differing variable). Every element call of the message is then answered from that answer: the predicted index at
//    the predicted stream position, Skip exactly the consumed bytes (never past them: a read past the end throws in the
//    EXE), return equal. An unexpected position or index drops the answer (the prediction cache) and falls back: until
//    T7c's form B (a pull per element) the fallback is a fresh compare operation from the current position, with one
//    LOUD line;
//  - loadDelta: the same, batched per message in the apply operation;
//  - debugDump(callStacks): the server's text from the compare's answer; name(): the cached names;
//  - every other slot answers the safe value with one LOUD line per slot.
// With server.cfg mp_sync_send=0 (the default; the server says so to the info operation) GetSyncArchive ends the game
// exactly as ticket 5367's R2 stop does (MixedLobbyStop), as before this ticket.
//
// The crossing (R1 note 3.3's kRt_SyncInfo / kRt_SyncCompare / kRt_SyncApply): the operations ride on the four generated
// method ids of GetSyncArchive itself (kM_ICvCity1_ / kM_ICvPlayer3_ / kM_ICvPlot1_ / kM_ICvUnit2_GetSyncArchive) with the
// object's own handle, so the server's generated dispatch resolves the object and hands its hand-written
// ServerHook_*_GetSyncArchive (server/src/remote/srv_remote_sync.cpp) the operation word and the payload; no new message
// id (vp_wire.h unchanged; lead-5393's decision on thread 5439, #39317). The wire after the handle: u32 kMagic, u32 op,
// then: info nothing; compare and apply u32 first index, bytes (u32 length, the bytes); stop str reason. RETURN: info u32
// status (kOk / kOff), with kOk u32 N and N x str; compare u32 status, kOk: u32 count, count x (u32 index, u32 consumed,
// u32 equal, and when not equal str text), kDifferentList: u32 the index, u32 N; apply the same without equal and text;
// stop never returns (the server ends the game through SrvRemote::ReportAndExit, D118).
//
// The core (this header and the part of proxy_sync_archive.cpp outside the runtime glue) needs no DLL header and no proxy
// runtime: with VP_SYNC_ARCHIVE_OFFLINE it is tested on its own (proxy/tests/sync/sync_recv_unit.cpp, also under MSVC
// /fsanitize=address); the EXE's stream, the server and the stops are a Backend of function pointers.
// D228: no EXE write; the EXE only receives objects of the proxy. D83: the look-alikes are laid out from the SDK headers in
// the DLL's source (FirePlace/include/FireWorks/FAutoArchive.h, FAutoVariableBase.h), never from the EXE.
// Toolchain of the proxy: clang-cl -m32, the VC9 headers, msvcr90, C++11 at most. Hand-written.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "vpipc/marshal.h"

class FDataStream;   // the EXE's read stream; the core reaches it only through Backend

namespace ProxySyncArchive
{
// The four kinds (the numbers of ProxySyncSend::Kind and SrvRemoteSync::Kind)
enum Kind
{
	kUnit = 0,
	kPlot = 1,
	kCity = 2,
	kPlayer = 3
};
const char* KindName(Kind k);   // "unit", "plot", "city", "player"; "?" otherwise

// The wire (srv_remote_sync.h has the same values; proxy/tests/sync/test_sync_recv.py compares them)
const uint32_t kMagic = 0x31525356u;   // "VSR1"
enum Op
{
	kOpInfo = 1,
	kOpCompare = 2,
	kOpApply = 3,
	kOpStop = 4
};
enum Status
{
	kOk = 0,
	kOff = 1,             // info: server.cfg mp_sync_send is 0 (R2's stop stays)
	kDifferentList = 2    // compare / apply: an index >= N in the payload: another list (the sentinel's stop)
};
const uint32_t kPadding = 4096u;      // P: sentinel entries behind the N variables (16 KB of pointers per kind)
const uint32_t kMaxVars = 65536u;     // more variables than this in one kind is not a DLL's archive
const uint32_t kMaxBytes = 1048576u;  // a received check's payload over 1 MiB is refused (ProxySyncSend::kMaxBytes)

typedef std::vector<std::pair<std::string, std::string> > CallStacks;

// One entry of a compare's or an apply's answer
struct Entry
{
	uint32_t index;
	uint32_t consumed;   // the value's bytes the DLL's reader took
	bool equal;          // compare only
	std::string text;    // compare only, when not equal: the variable's debugDump text
	Entry() : index(0), consumed(0), equal(true) {}
};
struct Reply
{
	uint32_t status;     // Status
	uint32_t badIndex;   // kDifferentList
	uint32_t n;          // kDifferentList: the server's N
	std::vector<Entry> entries;
	Reply() : status(kOk), badIndex(0), n(0) {}
};
struct Info
{
	uint32_t status;     // kOk or kOff
	std::vector<std::string> names;
	Info() : status(kOff) {}
};

// The wire's encoding (requests) and decoding (answers). Decode: false when the RETURN does not hold what the wire says
// (cut short, a count over the limits, bytes left over).
void EncodeRequest(vpipc::Writer& w, Op op, uint32_t first, const char* p, uint32_t n);   // stop: p, n = the reason
bool DecodeInfo(vpipc::Reader& r, Info& out);
bool DecodeReply(Op op, vpipc::Reader& r, Reply& out);
// The consistency of an answer for a payload of n bytes whose first entry is `first`: the first index, every index below
// nVars, and the entries' bytes (value, then 4 bytes of index before each next value) exactly n. "" when it holds.
std::string CheckReply(const Reply& r, uint32_t first, uint32_t n, uint32_t nVars);

// What the core needs from the runtime (the glue) or from a test
struct Backend
{
	// The EXE's read stream (an FDataStream of the EXE: GetSizeLeft +0x34, GetPosition +0x20, ReadIt +0x04,
	// SetPosition +0x24, Skip +0x0C)
	uint32_t (*sizeLeft)(FDataStream* s);
	uint32_t (*position)(FDataStream* s);
	void (*read)(FDataStream* s, uint32_t n, void* buf);
	void (*setPosition)(FDataStream* s, uint32_t pos);
	void (*skip)(FDataStream* s, uint32_t n);
	// The server: false when the call failed (the reply is not valid then)
	bool (*info)(Kind k, vpipc::Handle h, Info& out);
	bool (*call)(Kind k, vpipc::Handle h, Op op, uint32_t first, const char* p, uint32_t n, Reply& out);
	// The ends of the game; none returns in the product (a test's may throw).
	void (*stopOff)(Kind k, vpipc::Handle h);                             // R2's stop exactly as 5367 (switch off)
	void (*stopSentinel)(Kind k, vpipc::Handle h, const char* reason);    // R2's message: another list
	void (*stopGeneric)(Kind k, vpipc::Handle h, const char* reason);     // the server's generic route (T7a's)
	// One log line (vpproxy.log); NULL: nowhere
	void (*log)(const char* line);
};
void SetBackend(const Backend& b);

class KindState;

// The element look-alike: FAutoVariableBase.h's virtual order (x86 slots +0x00 ... +0x2C). index < 0: the sentinel.
class Element
{
public:
	Element(KindState* ks, int32_t index);
	virtual ~Element();                                                       // +0x00
	virtual void load(FDataStream& loadFrom);                                 // +0x04
	virtual void loadDelta(FDataStream& loadFrom);                            // +0x08 the apply
	virtual void save(FDataStream& saveTo) const;                             // +0x0C
	virtual void saveDelta(FDataStream& saveTo) const;                        // +0x10
	virtual void clearDelta();                                                // +0x14
	virtual bool compare(FDataStream& otherValue) const;                      // +0x18 the compare
	virtual void reset();                                                     // +0x1C
	virtual const std::string& name() const;                                  // +0x20
	virtual void setStackTraceRemark();                                       // +0x24
	virtual std::string debugDump(const CallStacks& callStacks) const;        // +0x28
	virtual std::string toString() const;                                     // +0x2C
	static void operator delete(void*) {}   // the EXE never owns one; a stray delete frees nothing

	KindState* m_ks;
	int32_t m_index;

private:
	Element(const Element&);
	Element& operator=(const Element&);
};

// The archive look-alike: FAutoArchive.h's virtual order, then a VC9 std::vector's words (allocator word, first, last,
// end: the EXE reads first at +8) over the shared list, then an empty VC9 std::set (FAutoArchive's m_deltas). On x86 with
// the VC9 headers: 32 bytes, as FAutoArchive (proxy_sync_archive.cpp checks it at compile time).
class Archive
{
public:
	Archive();
	virtual ~Archive();                                                                     // +0x00
	virtual const std::string* getVariableName(const Element& var) const;                   // +0x04 NULL, as VP's
	virtual void setVariableName(const Element& var, const std::string& name) const;        // +0x08
	virtual std::string debugDump(const Element& var) const;                                // +0x0C
	virtual std::string stackTraceRemark(const Element& var) const;                         // +0x10
	static void operator delete(void*) {}

	uint32_t m_alloc;          // +0x04 the vector's allocator word
	Element** m_first;         // +0x08 the list (N + kPadding entries)
	Element** m_last;          // +0x0C first + N
	Element** m_end;           // +0x10 first + N + kPadding
	std::set<void*> m_deltas;  // +0x14 empty

private:
	Archive(const Archive&);
	Archive& operator=(const Archive&);
};

// The hook's body: the archive of kind k for the object with handle h, made on the first call of the kind (the info
// operation; switch off, a failed call or an older server: Backend::stopOff). Sets the archive's current object and
// thread and starts a new message (the previous message's answers are dropped). Never returns NULL.
Archive* Open(Kind k, vpipc::Handle h);

// Counters since the process started (or the last ResetForTest)
struct Stats
{
	long opens, infos, compares, applies;   // round trips: infos, compares, applies
	long answered;                          // element calls answered from a cached answer
	long broken;                            // predictions that broke (dropped caches)
	long loudSlots;                         // slots logged LOUD (one line each)
};
Stats GetStats();
// The kind's list words for a test: N, the storage, the sentinel (NULL before the kind's first Open)
uint32_t VarCount(Kind k);
Element* const* Storage(Kind k);
const Element* Sentinel(Kind k);
Archive* ArchiveOf(Kind k);
// Offline tests only: forget every kind (frees what the kinds made). Never called by the product.
void ResetForTest();
}  // namespace ProxySyncArchive
