/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
//!	 \file		CvLuaSupport.cpp
//!  \brief     Private implementation of the Gamecore Lua framework.
//!
//!		This file includes methods for registering game data w/ Lua.
//!
//+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
#include <CvGameCoreDLLPCH.h>
#include "CvLuaSupport.h"
#include "CvLuaEnums.h"
#include "CvLuaFractal.h"
#include "CvLuaGameInfo.h"
#include "CvLuaMap.h"
#include "CvLuaGame.h"
#include "CvLuaPlayer.h"
#include "CvLuaTeam.h"
#include "CvLuaExe.h"

//------------------------------------------------------------------------------
// Utility methods
//------------------------------------------------------------------------------
bool luaL_optbool(lua_State* L, int idx, bool bdefault)
{
	if(lua_isnoneornil(L, idx))
	{
		return bdefault;
	}
	else
	{
		return (bool)lua_toboolean(L, idx);
	}
}

//------------------------------------------------------------------------------
void LuaSupport::RegisterScriptData(lua_State* L)
{
	CvLuaEnums::Register(L);
	CvLuaFractal::Register(L);
	CvLuaGameInfo::Register(L);
	CvLuaMap::Register(L);
	CvLuaGame::Register(L);
	CvLuaPlayer::Register(L);
	CvLuaTeam::Register(L);
	CvLuaExe::RegisterGlobals(L);
}

//------------------------------------------------------------------------------
void LuaSupport::DumpCallStack(lua_State* L)
{
	for(int i = 1; i < 10; ++i)
	{
		lua_Debug ar;
		if(lua_getstack(L, i, &ar))
		{
			lua_getinfo(L, "Sl", &ar);
			if(ar.currentline > 0)
			{
				FStringFixedBuffer(szTemp, 512);
				szTemp.Format("%s:%d\n", (ar.source)?ar.source:"", ar.currentline);
				OutputDebugString(szTemp.c_str());
			}
		}
	}
}

//------------------------------------------------------------------------------
// x64: the deferred hook queue of LuaSupport::DeferredHookScope (see CvLuaSupport.h).
namespace
{
	struct DeferredHookArg
	{
		ICvEngineScriptSystemArgs1::ArgType eType;
		int iValue;
		float fValue;
		bool bValue;
		std::string strValue;
		DeferredHookArg() : eType(ICvEngineScriptSystemArgs1::ARGTYPE_NONE), iValue(0), fValue(0.f), bValue(false) {}
	};
	struct DeferredHook
	{
		std::string strName;
		std::vector<DeferredHookArg> vArgs;
	};
	int s_iDeferredHookDepth = 0;
	DWORD s_uiDeferredHookThread = 0;
	std::vector<DeferredHook> s_vDeferredHooks;

	// Copies a hook's arguments for later. Anything that cannot be read back
	// exactly is not deferred: the hook then runs at once, as before.
	bool DeferHook(const char* szName, ICvEngineScriptSystemArgs1* args)
	{
		if (s_iDeferredHookDepth <= 0 || GetCurrentThreadId() != s_uiDeferredHookThread)
			return false;
		DeferredHook kHook;
		kHook.strName = szName;
		const unsigned int uiCount = args ? args->Count() : 0;
		// The engine's argument indices may start at 0 or 1; detect which.
		const unsigned int uiFirst = (uiCount > 0 && args->GetType(0) == ICvEngineScriptSystemArgs1::ARGTYPE_NONE) ? 1 : 0;
		for (unsigned int i = 0; i < uiCount; ++i)
		{
			DeferredHookArg kArg;
			kArg.eType = args->GetType(uiFirst + i);
			bool bRead = true;
			switch (kArg.eType)
			{
			case ICvEngineScriptSystemArgs1::ARGTYPE_NULL:
				break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_BOOL:
				bRead = args->GetBool(uiFirst + i, kArg.bValue);
				break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_INT:
				bRead = args->GetInt(uiFirst + i, kArg.iValue);
				break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_FLOAT:
				bRead = args->GetFloat(uiFirst + i, kArg.fValue);
				break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_STRING:
			{
				char* szValue = NULL;
				bRead = args->GetString(uiFirst + i, szValue) && szValue;
				if (bRead)
					kArg.strValue = szValue;
				break;
			}
			default:
				bRead = false;
			}
			if (!bRead)
			{
				return false;
			}
			kHook.vArgs.push_back(kArg);
		}
		s_vDeferredHooks.push_back(kHook);
		return true;
	}
}

LuaSupport::DeferredHookScope::DeferredHookScope() : m_bActive(true)
{
	if (s_iDeferredHookDepth++ == 0)
		s_uiDeferredHookThread = GetCurrentThreadId();
}

LuaSupport::DeferredHookScope::~DeferredHookScope()
{
	Flush();
}

void LuaSupport::DeferredHookScope::Flush()
{
	if (!m_bActive)
		return;
	m_bActive = false;
	if (--s_iDeferredHookDepth > 0)
		return;
	std::vector<DeferredHook> vHooks;
	vHooks.swap(s_vDeferredHooks);
	ICvEngineScriptSystem1* pkScriptSystem = gDLL->GetScriptSystem();
	if (!pkScriptSystem)
		return;
	for (size_t iHook = 0; iHook < vHooks.size(); ++iHook)
	{
		const DeferredHook& kHook = vHooks[iHook];
		CvLuaArgsHandle args;
		for (size_t i = 0; i < kHook.vArgs.size(); ++i)
		{
			const DeferredHookArg& kArg = kHook.vArgs[i];
			switch (kArg.eType)
			{
			case ICvEngineScriptSystemArgs1::ARGTYPE_BOOL: args->Push(kArg.bValue); break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_INT: args->Push(kArg.iValue); break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_FLOAT: args->Push(kArg.fValue); break;
			case ICvEngineScriptSystemArgs1::ARGTYPE_STRING: args->Push(kArg.strValue.c_str(), kArg.strValue.size()); break;
			default: args->PushNULL(); break;
			}
		}
		bool bResult = false;
		LuaSupport::CallHook(pkScriptSystem, kHook.strName.c_str(), args.get(), bResult);
	}
}

//------------------------------------------------------------------------------
bool LuaSupport::CallHook(ICvEngineScriptSystem1* pkScriptSystem, const char* szName, ICvEngineScriptSystemArgs1* args, bool& value)
{
	// x64: while a DeferredHookScope is active (CvPlayer::acquireCity), queue the hook instead of
	// running it now: its UI script would read the plot's half-deleted city.
	if (DeferHook(szName, args))
		return false;

	// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
	bool bHadLock = gDLL->HasGameCoreLock();
	if(bHadLock)
		gDLL->ReleaseGameCoreLock();
	bool bResult = pkScriptSystem->CallHook(szName, args, value);
	if(bHadLock)
		gDLL->GetGameCoreLock();
	return bResult;
}

//------------------------------------------------------------------------------
bool LuaSupport::CallTestAll(ICvEngineScriptSystem1* pkScriptSystem, const char* szName, ICvEngineScriptSystemArgs1* args, bool& value)
{
	// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
	bool bHadLock = gDLL->HasGameCoreLock();
	if(bHadLock)
		gDLL->ReleaseGameCoreLock();
	bool bResult = pkScriptSystem->CallTestAll(szName, args, value);
	if(bHadLock)
		gDLL->GetGameCoreLock();
	return bResult;
}

//------------------------------------------------------------------------------
bool LuaSupport::CallTestAny(ICvEngineScriptSystem1* pkScriptSystem, const char* szName, ICvEngineScriptSystemArgs1* args, bool& value)
{
	// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
	bool bHadLock = gDLL->HasGameCoreLock();
	if(bHadLock)
		gDLL->ReleaseGameCoreLock();
	bool bResult = pkScriptSystem->CallTestAny(szName, args, value);
	if(bHadLock)
		gDLL->GetGameCoreLock();
	return bResult;
}

//------------------------------------------------------------------------------
bool LuaSupport::CallAccumulator(_In_ ICvEngineScriptSystem1* pkScriptSystem, _In_z_ const char* szName, _In_opt_ ICvEngineScriptSystemArgs1* args, int& value)
{
	// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
	bool bHadLock = gDLL->HasGameCoreLock();
	if(bHadLock)
		gDLL->ReleaseGameCoreLock();
	bool bResult = pkScriptSystem->CallAccumulator(szName, args, value);
	if(bHadLock)
		gDLL->GetGameCoreLock();
	return bResult;
}

//------------------------------------------------------------------------------
bool LuaSupport::CallAccumulator(_In_ ICvEngineScriptSystem1* pkScriptSystem, _In_z_ const char* szName, _In_opt_ ICvEngineScriptSystemArgs1* args, float& value)
{
	// Must release our lock so that if the main thread has the Lua lock and is waiting for the Game Core lock, we don't freeze
	bool bHadLock = gDLL->HasGameCoreLock();
	if(bHadLock)
		gDLL->ReleaseGameCoreLock();
	bool bResult = pkScriptSystem->CallAccumulator(szName, args, value);
	if(bHadLock)
		gDLL->GetGameCoreLock();
	return bResult;
}

//------------------------------------------------------------------------------
