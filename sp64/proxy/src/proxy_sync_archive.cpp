// proxy_sync_archive.cpp - the hand-written proxy hooks of the four GetSyncArchive() of ICvCity1, ICvPlayer1,
// ICvPlot1 and ICvUnit1 (generated for the newest interface of each chain: ICvCity1, ICvPlayer3, ICvPlot1,
// ICvUnit2). The x64 core's multiplayer sync-check deltas are sent through send{SyncCheck} and applied on the
// receiver by the EXE's FAutoArchive::loadDelta, which walks the variable list of the archive this call returns
// and calls each variable's virtual loadDelta(FDataStream&). The real archive lives in the server process, so the
// proxy returns a mirror archive with one placeholder variable per server archive entry. Each placeholder forwards
// the still-unread bytes to the server (kRt_SyncVarLoadDelta); the server calls the real variable's loadDelta and
// returns how many bytes it consumed, and the proxy advances the EXE's stream by that count.
#include "proxy_rt_internal.h"
#include "vp_ids.gen.h"
#include "proxy_ifaces.gen.h"
#include <FireWorks/FAutoArchive.h>
#include <FireWorks/FAutoVariableBase.h>
#include <FireWorks/FDataStream.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace
{
enum SyncArchiveKind : uint32_t
{
	kSyncArchiveCity = 1,
	kSyncArchivePlayer = 2,
	kSyncArchivePlot = 3,
	kSyncArchiveUnit = 4
};

// The mirror must never return an archive the EXE cannot index safely: log the failed call with
// its details, write the failure report and end the game.
__declspec(noreturn) void SyncAbort(const char* fmt, ...)
{
	char message[480];
	va_list args;
	va_start(args, fmt);
	_vsnprintf_s(message, sizeof(message), _TRUNCATE, fmt, args);
	va_end(args);
	ProxyRtInt::SyncArchiveAbort(message);
}

class SyncArchiveMirror;

class SyncVarMirror : public FAutoVariableBase
{
	friend class SyncArchiveMirror;
public:
	SyncVarMirror(SyncArchiveMirror& owner, uint32_t index);
	virtual ~SyncVarMirror() {}

	virtual void load(FDataStream& loadFrom) override { apply(loadFrom); }
	virtual void loadDelta(FDataStream& loadFrom) override { apply(loadFrom); }
	virtual void save(FDataStream&) const override {}
	virtual void saveDelta(FDataStream&) const override {}
	virtual void clearDelta() override {}
	virtual bool compare(FDataStream&) const override { return true; }
	virtual void reset() override {}
	virtual const std::string& name() const override
	{
		static const std::string s_name("sync-mirror");
		return s_name;
	}
	virtual void setStackTraceRemark() override {}
	virtual std::string debugDump(const std::vector<std::pair<std::string, std::string> >&) const override
	{
		return std::string();
	}
	virtual std::string toString() const override { return std::string(); }

private:
	void apply(FDataStream& stream);
	SyncArchiveMirror& m_owner;
	uint32_t m_index;
};

class SyncArchiveMirror : public FAutoArchive
{
public:
	SyncArchiveMirror()
		: FAutoArchive()
		, m_handle()
		, m_kind(0)
		, m_vars()
	{
	}
	virtual ~SyncArchiveMirror()
	{
		for (size_t i = 0; i < m_vars.size(); ++i)
			delete m_vars[i];
	}

	void configure(const vpipc::Handle& h, uint32_t kind, uint32_t count)
	{
		m_handle = h;
		m_kind = kind;
		if (m_vars.size() != count)
		{
			for (size_t i = 0; i < m_vars.size(); ++i)
				delete m_vars[i];
			m_vars.clear();
			m_vars.reserve(count);
			for (uint32_t i = 0; i < count; ++i)
				m_vars.push_back(new SyncVarMirror(*this, i));
		}
		else
		{
			for (uint32_t i = 0; i < count; ++i)
				m_vars[i]->m_index = i;
		}
		m_contents.clear();
		m_contents.reserve(count);
		for (uint32_t i = 0; i < count; ++i)
			m_contents.push_back(m_vars[i]);
	}

	virtual const std::string* getVariableName(const FAutoVariableBase&) const override
	{
		return &m_emptyName;
	}
	virtual void setVariableName(const FAutoVariableBase&, const std::string&) const override {}
	virtual std::string debugDump(const FAutoVariableBase&) const override { return std::string(); }
	virtual std::string stackTraceRemark(const FAutoVariableBase&) const override { return std::string(); }

	static uint32_t QueryCount(const vpipc::Handle& h, uint32_t method)
	{
		const char* key = vpk_method_key(method);
		if (!key)
			key = "(unknown method)";
		vpipc::Channel& ch = ProxyRt::Chan();
		vpipc::Writer& w = ProxyRt::Begin(ch, method);
		w.handle(h);
		vpipc::Reader r;
		if (!ProxyRt::End(ch, method, r))
			SyncAbort("sync-archive bridge: %s: the variable-count call failed", key);
		const uint32_t count = r.u32();
		ProxyRt::DecodeCheck(method, r);
		if (!r.ok())
			SyncAbort("sync-archive bridge: %s: the variable-count reply was malformed", key);
		return count;
	}

	vpipc::Handle m_handle;
	uint32_t m_kind;
	std::vector<SyncVarMirror*> m_vars;
	std::string m_emptyName;
};

SyncVarMirror::SyncVarMirror(SyncArchiveMirror& owner, uint32_t index)
	: FAutoVariableBase("sync-mirror", owner)
	, m_owner(owner)
	, m_index(index)
{
}

void SyncVarMirror::apply(FDataStream& stream)
{
	const uint32_t pos = stream.GetPosition();
	const uint32_t end = stream.GetEOF();
	const uint32_t left = end > pos ? end - pos : 0;
	if (!left)
		SyncAbort("sync-archive bridge: loadDelta has no unread bytes (kind %u, variable %u)",
		          m_owner.m_kind, m_index);
	std::vector<char> bytes(left);
	uint32_t got = 0;
	while (got < left)
	{
		const uint32_t n = stream.ReadIt(left - got, &bytes[got]);
		if (!n)
			SyncAbort("sync-archive bridge: short read from the archive stream (kind %u, variable %u)",
			          m_owner.m_kind, m_index);
		got += n;
	}

	const uint32_t method = vpw::kRt_SyncVarLoadDelta;
	vpipc::Channel& ch = ProxyRt::Chan();
	vpipc::Writer& w = ProxyRt::Begin(ch, method);
	w.handle(m_owner.m_handle);
	w.u32(m_owner.m_kind);
	w.u32(m_index);
	w.u32(got);
	if (got)
		w.bytes(&bytes[0], got);
	vpipc::Reader r;
	if (!ProxyRt::End(ch, method, r))
		SyncAbort("sync-archive bridge: applying kind %u variable %u failed", m_owner.m_kind, m_index);
	const uint32_t used = r.u32();
	ProxyRt::DecodeCheck(method, r);
	if (!r.ok())
		SyncAbort("sync-archive bridge: applying kind %u variable %u returned a malformed reply",
		          m_owner.m_kind, m_index);
	if (!used || used > got)
		SyncAbort("sync-archive bridge: kind %u variable %u reported %u consumed of %u bytes",
		          m_owner.m_kind, m_index, used, got);

	// The EXE's stream is an FMemoryStream; Rewind + Skip puts it exactly after the bytes the real variable read.
	stream.Rewind();
	stream.Skip(pos + used);
}

SyncArchiveMirror* Mirror()
{
	static __declspec(thread) SyncArchiveMirror* s_mirror = NULL;
	if (!s_mirror)
		s_mirror = new SyncArchiveMirror();
	return s_mirror;
}
}  // namespace

// The base classes come from the closed FireWorks library in the EXE; the proxy only needs its own minimal definitions
// for the placeholder archive and variables. Their layout (vptr, m_contents vector, m_deltas set) matches the EXE.
FAutoArchive::FAutoArchive()
	: m_contents()
	, m_deltas()
{
}
FAutoArchive::~FAutoArchive()
{
}
FAutoVariableBase::FAutoVariableBase(const std::string&, FAutoArchive&)
{
}
FAutoVariableBase::~FAutoVariableBase()
{
}
std::string FAutoVariableBase::debugDump(const std::vector<std::pair<std::string, std::string> >&) const
{
	return std::string();
}

FAutoArchive& ProxyHook_ICvCity1_GetSyncArchive(Proxy_ICvCity1& self)
{
	const vpipc::Handle h = self.ProxyHandle();
	const uint32_t count = SyncArchiveMirror::QueryCount(h, kM_ICvCity1_GetSyncArchive);
	SyncArchiveMirror* m = Mirror();
	m->configure(h, kSyncArchiveCity, count);
	return *m;
}

FAutoArchive& ProxyHook_ICvPlayer3_GetSyncArchive(Proxy_ICvPlayer3& self)
{
	const vpipc::Handle h = self.ProxyHandle();
	const uint32_t count = SyncArchiveMirror::QueryCount(h, kM_ICvPlayer3_GetSyncArchive);
	SyncArchiveMirror* m = Mirror();
	m->configure(h, kSyncArchivePlayer, count);
	return *m;
}

FAutoArchive& ProxyHook_ICvPlot1_GetSyncArchive(Proxy_ICvPlot1& self)
{
	const vpipc::Handle h = self.ProxyHandle();
	const uint32_t count = SyncArchiveMirror::QueryCount(h, kM_ICvPlot1_GetSyncArchive);
	SyncArchiveMirror* m = Mirror();
	m->configure(h, kSyncArchivePlot, count);
	return *m;
}

FAutoArchive& ProxyHook_ICvUnit2_GetSyncArchive(Proxy_ICvUnit2& self)
{
	const vpipc::Handle h = self.ProxyHandle();
	const uint32_t count = SyncArchiveMirror::QueryCount(h, kM_ICvUnit2_GetSyncArchive);
	SyncArchiveMirror* m = Mirror();
	m->configure(h, kSyncArchiveUnit, count);
	return *m;
}
