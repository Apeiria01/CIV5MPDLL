// srv_sync_archive.cpp - server halves of the multiplayer sync archive bridge (SP64 out-of-process receiver).
//
// The game EXE receives peer sync-check deltas and calls GetSyncArchive() on the DLL's city/player/plot/unit
// wrappers, then runs the archive's loadDelta(stream): for each changed variable index it calls that variable's
// virtual loadDelta with the serialized remote value. The real FAutoArchive objects live here in the x64 DLL, so:
//   - ServerHook_ICv*_GetSyncArchive returns only the variable count for the proxy's mirror archive;
//   - kRt_SyncVarLoadDelta carries the unread bytes to this process, applies them to the real variable at the
//     given index, and returns the number of bytes the variable consumed.
#include "srv_remote.h"
#include "vp_ids.gen.h"
#include "server_hooks.gen.h"
#include <FireWorks/FMemoryStream.h>
#include <FireWorks/FAutoArchive.h>
#include <FireWorks/FAutoVariableBase.h>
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

FAutoArchive* ResolveArchive(const vpipc::Handle& h, uint32_t kind)
{
	switch (kind)
	{
	case kSyncArchiveCity:
	{
		ICvCity1* p = static_cast<ICvCity1*>(SrvRt::Resolve(h, kT_ICvCity1));
		return p ? &p->GetSyncArchive() : NULL;
	}
	case kSyncArchivePlayer:
	{
		ICvPlayer3* p = static_cast<ICvPlayer3*>(SrvRt::Resolve(h, kT_ICvPlayer3));
		return p ? &p->GetSyncArchive() : NULL;
	}
	case kSyncArchivePlot:
	{
		ICvPlot1* p = static_cast<ICvPlot1*>(SrvRt::Resolve(h, kT_ICvPlot1));
		return p ? &p->GetSyncArchive() : NULL;
	}
	case kSyncArchiveUnit:
	{
		ICvUnit2* p = static_cast<ICvUnit2*>(SrvRt::Resolve(h, kT_ICvUnit2));
		return p ? &p->GetSyncArchive() : NULL;
	}
	default:
		return NULL;
	}
}

bool ArchiveCount(ICvCity1* self, vpipc::Reader&, vpipc::Writer& ret, vpipc::Channel&)
{
	if (!self)
		return false;
	ret.u32(static_cast<uint32_t>(self->GetSyncArchive().variableCount()));
	return true;
}
}  // namespace

bool ServerHook_ICvCity1_GetSyncArchive(ICvCity1* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	return ArchiveCount(self, args, ret, ch);
}

bool ServerHook_ICvPlayer3_GetSyncArchive(ICvPlayer3* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)args;
	(void)ch;
	if (!self)
		return false;
	ret.u32(static_cast<uint32_t>(self->GetSyncArchive().variableCount()));
	return true;
}

bool ServerHook_ICvPlot1_GetSyncArchive(ICvPlot1* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)args;
	(void)ch;
	if (!self)
		return false;
	ret.u32(static_cast<uint32_t>(self->GetSyncArchive().variableCount()));
	return true;
}

bool ServerHook_ICvUnit2_GetSyncArchive(ICvUnit2* self, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	(void)args;
	(void)ch;
	if (!self)
		return false;
	ret.u32(static_cast<uint32_t>(self->GetSyncArchive().variableCount()));
	return true;
}

namespace SrvRemote
{
bool HandleSyncArchiveRt(uint32_t method, vpipc::Reader& args, vpipc::Writer& ret, vpipc::Channel& ch)
{
	switch (method)
	{
	case vpw::kRt_SyncVarLoadDelta:
	{
		const vpipc::Handle h = args.handle();
		const uint32_t kind = args.u32();
		const uint32_t index = args.u32();
		uint32_t n = 0;
		const uint8_t* p = args.bytes(&n);
		if (!args.ok())
			return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "kRt_SyncVarLoadDelta: bad arguments");
		FAutoArchive* archive = ResolveArchive(h, kind);
		FAutoVariableBase* var = archive ? archive->variableAt(index) : NULL;
		if (!var)
			return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadHandle, "kRt_SyncVarLoadDelta: bad archive handle or variable index");
		if (n && !p)
			return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadArguments, "kRt_SyncVarLoadDelta: missing value bytes");
		FMemoryStream ms;
		ms.Init((int)n, p, false);
		var->loadDelta(ms);
		const uint32_t used = ms.GetPosition();
		if (!used || used > n)
			return SrvRt::DispatchFail(ch, ret, vpw::kStatusBadArguments,
			                           "kRt_SyncVarLoadDelta: the variable reported an invalid byte count");
		ret.u32(used);
		return true;
	}
	default:
		return false;
	}
}
}  // namespace SrvRemote