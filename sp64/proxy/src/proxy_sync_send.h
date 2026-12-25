// proxy_sync_send.h - ticket 5438 (epic 5393 T7a, R1's send half; upstream knowledge base research/07-architecture-decisions/
// design-2026-12-08-mp-real-sync-checks.md 3.2, not in this fork): the proxy's side of the DLL's four sync check sends,
// ICvEngineUtility1::send{Unit,Plot,City,Player}SyncCheck. The server's bodies (server/src/remote/srv_remote_sync.cpp,
// behind server.cfg mp_sync_send) hand the DLL's stream bytes, the object's ids and the call-stack pairs across; the
// proxy's hooks (proxy_sync_send.cpp, EngHook_ICvEngineUtility4_send*SyncCheck) decode them, build the EXE an
// FMemoryStream look-alike (Stream, below) and a VC9 vector of string pairs on the stack, and call the EXE's own send,
// which copies everything into its net message before it returns (research/03-dll-engine-boundary/
// sync-archives-multiplayer.md 3.2 [C, 5380]: it reads only the stream's word at +0x14, the inlined GetBuf, and the
// virtual GetEOF at +0x30, and the vector's first and last element words, +4 and +8). D228: no EXE write; the EXE only
// receives objects of the proxy. D83: the look-alike is laid out from the SDK headers in the DLL's source
// (FirePlace/include/FireWorks/FDataStream.h and FMemoryStream.h), never from the EXE.
//
// The core (this header, and the part of proxy_sync_send.cpp outside the runtime glue) needs no DLL header and no proxy
// runtime: built with VP_SYNC_SEND_OFFLINE it is tested on its own (proxy/tests/sync/sync_send_unit.cpp, also under MSVC
// /fsanitize=address). Toolchain of the proxy: clang-cl -m32, the VC9 headers, msvcr90, C++11 at most.
// Hand-written. SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace vpipc
{
class Reader;
}

namespace ProxySyncSend
{
// The four sends; the numbers are not on the wire (each send has its own method id).
enum Kind
{
	kUnit = 0,
	kPlot = 1,
	kCity = 2,
	kPlayer = 3
};
const char* KindName(Kind k);   // "unit", "plot", "city", "player"; "?" for anything else

// The limits the server checks before the crossing (server/src/remote/srv_remote_sync.h, the same values; the test
// compares them). A sync check carries one object's changed variables: some bytes to a few KB (design note 5); a stream
// over 1 MiB is not a sync check the DLL can have meant.
const uint32_t kMaxBytes = 1048576u;
const uint32_t kMaxCallStacks = 65536u;

enum Result
{
	kOk = 0,
	kEmpty,          // the stream has no byte (a sync check always carries its 4-byte count)
	kTooLarge,       // over kMaxBytes
	kBadArguments,   // the payload does not hold what the wire says (cut short, a pair count it does not carry, bytes
	                 // left over, a plot coordinate outside a short, an unknown kind)
	kNoEngine        // no EXE object to call
};
const char* ResultText(Result r);   // "sent" for kOk

typedef std::vector<std::pair<std::string, std::string> > CallStacks;

// One decoded send. The bytes are a copy: the CALL's payload is valid only until a nested call on the channel.
struct Message
{
	Kind kind;
	int32_t player;
	int32_t id;   // unit or city
	int32_t x;    // plot
	int32_t y;    // plot
	std::vector<char> bytes;
	CallStacks callStacks;
	Message() : kind(kPlayer), player(0), id(0), x(0), y(0) {}
};

// The CALL's arguments after the engine handle (the wire, written by srv_remote_sync.cpp Encode): i32 player; unit and
// city: i32 id; plot: i32 x, i32 y; bytes (u32 length, the bytes); u32 pairs; pairs x (str, str). RETURN: nothing.
// Everything must be read and nothing may be left over. The bytes are copied only when the result is kOk.
Result Decode(Kind kind, vpipc::Reader& args, Message& m);

// The FMemoryStream look-alike: FDataStream.h's virtual order, then FMemoryStream.h's two new virtuals (Init, Uninit);
// FDataStream's fields, then FMemoryStream's: 48 bytes on x86, m_pStart at +0x14 (proxy_sync_send.cpp checks all of it
// against the headers at compile time; proxy/tests/sync/test_sync_send.py checks the order name by name). The proxy
// does not link FireWorks (D332: the base constructors are library code), so the class is its own, with the same
// virtual order; the EXE gets it as an FMemoryStream&. A read-only stream over a buffer the caller keeps alive:
// GetEOF is the size; every other slot answers as a memory stream would (WriteIt refused, nothing grows), and, as the
// EXE's send calls none of them (5380), is counted and logged LOUD once per slot.
class Stream
{
public:
	Stream(const char* data, uint32_t size);
	virtual ~Stream();                                                  // +0x00
	virtual unsigned int ReadIt(unsigned int byteCount, void* buffer);  // +0x04
	virtual unsigned int WriteIt(unsigned int byteCount, const void* buffer);   // +0x08
	virtual void Skip(unsigned int deltaByteCount);                      // +0x0C
	virtual void Rewind();                                               // +0x10
	virtual bool AtEnd() const;                                          // +0x14
	virtual void FastFwd();                                              // +0x18
	virtual unsigned int GetBytesUsed() const;                           // +0x1C
	virtual unsigned int GetPosition() const;                            // +0x20
	virtual void SetPosition(unsigned int position);                     // +0x24
	virtual void Truncate();                                             // +0x28
	virtual void Flush();                                                // +0x2C
	virtual unsigned int GetEOF() const;                                 // +0x30: the one the EXE's send calls
	virtual unsigned int GetSizeLeft() const;                            // +0x34
	virtual void CopyToMem(void* mem);                                   // +0x38
	virtual void RaiseException(std::exception& kException) const;       // +0x3C
	virtual void Init(int size, const void* data, bool bRealloc);        // +0x40 (FMemoryStream's own)
	virtual void Uninit();                                               // +0x44 (FMemoryStream's own)

	// FDataStream's fields
	bool m_bEnableCB;              // +0x04 false
	int32_t m_eEndianness;         // +0x08 FEndian::ENDIAN_LITTLE (1)
	uint32_t m_uiBytesRead;        // +0x0C 0
	uint32_t m_uiPosition;         // +0x10 0
	// FMemoryStream's fields
	char* m_pStart;                // +0x14 the buffer (the EXE's inlined GetBuf reads this word)
	char* m_pData;                 // +0x18 the read position
	char* m_pStop;                 // +0x1C the end of the data
	char* m_pEndOfBuffer;          // +0x20 the end of the buffer (= m_pStop: nothing to grow into)
	bool m_bRealloc;               // +0x24 false
	bool m_bReallocMin;            // +0x25 false
	uint32_t m_uMemoryPool;        // +0x28 0
	uint32_t m_uMemoryTag;         // +0x2C 0

private:
	Stream(const Stream&);
	Stream& operator=(const Stream&);
};

// Calls of the look-alike's slots other than GetEOF (and the destructor) since the process started, and how many
// different slots have been logged (one LOUD line each).
long UnexpectedCalls();
long UnexpectedSlotsLogged();
// Look-alikes alive now (the tests check that none outlives its call).
long LiveStreams();

// Where the core's lines go (the runtime glue: vpproxy.log; the tests: their own sink). NULL: nowhere.
typedef void (*LogSink)(const char* line);
void SetLogSink(LogSink f);

// The EXE's send for one message: called with the look-alikes, which live only for the call.
typedef void (*ExeSend)(void* exe, const Message& m, Stream& s, const CallStacks& v);
// Builds the stream look-alike over m.bytes on the stack and calls send(exe, m, stream, m.callStacks). kNoEngine when
// exe or send is NULL, kEmpty or kTooLarge for the bytes (nothing called then).
Result Deliver(void* exe, const Message& m, ExeSend send);
}  // namespace ProxySyncSend
