// proxy_sync_archive.cpp - the hand-written proxy hooks of the four GetSyncArchive() of ICvCity1, ICvPlayer1,
// ICvPlot1 and ICvUnit1 (generated for the newest interface of each chain: ICvCity1, ICvPlayer3, ICvPlot1,
// ICvUnit2). Ported from VP64 0.1b8 (ticket 5367 / K68, fork #68; D118, D223). Before this file they were the
// generator's loud defaults on the engine -> DLL side (proxy_hook_defaults.gen.cpp), which returned a zeroed static
// FAutoArchive; the four hooks now replace those defaults (gen_runtime.py scans proxy/src for the definitions).
//
// The EXE calls them only on the receive half of the multiplayer out-of-sync check: another machine sent a sync
// check of a player, city, plot or unit, and the EXE runs its own compiled compare on the archive this call
// returns, reading the archive's variable list at each variable index of the peer's message with no bound check
// (research/03-dll-engine-boundary/sync-archives-multiplayer.md 1 and 3.1). A machine on the 64-bit path sends no
// sync checks (the server's send*SyncCheck are not served), so the sender is a machine without the patch: a mixed
// lobby. With the zeroed dummy the compare read through a NULL list (fork #68: an access violation on Next Turn,
// read of 4 x index); a well-formed empty archive would be read past its end the same way (section 5). So no answer
// is safe: the game ends on the first call through the error report with the player's reason
// (ProxyRtInt::MixedLobbyStop, proxy_rt.cpp). An all-SP64 game never calls these, and is unchanged.
#include "proxy_rt_internal.h"
#include "vp_ids.gen.h"
#include "proxy_ifaces.gen.h"

FAutoArchive& ProxyHook_ICvCity1_GetSyncArchive(Proxy_ICvCity1& self)
{
	ProxyRtInt::MixedLobbyStop("ICvCity1::GetSyncArchive()", "city", self.ProxyHandle());
}

FAutoArchive& ProxyHook_ICvPlayer3_GetSyncArchive(Proxy_ICvPlayer3& self)
{
	ProxyRtInt::MixedLobbyStop("ICvPlayer1::GetSyncArchive()", "player", self.ProxyHandle());
}

FAutoArchive& ProxyHook_ICvPlot1_GetSyncArchive(Proxy_ICvPlot1& self)
{
	ProxyRtInt::MixedLobbyStop("ICvPlot1::GetSyncArchive()", "plot", self.ProxyHandle());
}

FAutoArchive& ProxyHook_ICvUnit2_GetSyncArchive(Proxy_ICvUnit2& self)
{
	ProxyRtInt::MixedLobbyStop("ICvUnit1::GetSyncArchive()", "unit", self.ProxyHandle());
}
