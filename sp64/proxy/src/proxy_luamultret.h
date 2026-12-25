// proxy_luamultret.h - a kRtE_LuaCall that asks for every result (nret = LUA_MULTRET) gets every result through the
// engine's CallFunction. Hand-written.
//
// The server's engine-function stub always sends nret = LUA_MULTRET (kRtE_LuaCall, srv_remote_lua.cpp): the 64-bit
// side cannot know how many results a DLL-provided Lua function returns. The engine's
// ICvEngineScriptSystem1::CallFunction(L, nArgs, nRet) handles the error handler like this: it looks for one in the
// thread's globals (the function quicktraceback, else debug.traceback), puts it below the callee, calls lua_pcall and
// then takes the handler off the stack at index -1 - nRet. For a fixed nRet that index is the handler's; for
// LUA_MULTRET (-1) it is index 0, and lua_remove(L, 0) takes the value on TOP off instead: the last result is lost and
// the handler stays below the others as if it were the first result.
// A function that returns one table (a map script's GetMapInitData, GetGameInitialItemsOverrides) then comes back as
// the handler function alone: the DLL finds no table and falls back to its defaults, so a Huge map gets the world
// size's own grid (stock Europe.lua: 128 x 80 for 85 x 68), and maps that do not wrap get a fog fault of their own,
// hidden behind it. The handler is found in a normal game: config.ini's EnableLuaDebugLibrary 1 and 0 alike.
//
// So LUA_MULTRET is never given to the engine. Pack below is pushed below the callee and the engine is asked for one
// result: a table of the callee's results, which is unpacked onto the stack. The engine's own call is kept: its Lua
// lock, its error handler and its "Runtime Error" line in Lua.log stay as they were.
// Test: sp64/proxy/tests/luamultret (test_luamultret.py; the engine's handling of the handler is stood in for there).
#ifndef PROXY_LUAMULTRET_H
#define PROXY_LUAMULTRET_H

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace ProxyLuaMultret
{
// A C function for the engine to call in the callee's place. Stack on entry: the callee, then its arguments.
// Returns one table: [1..n] the callee's results (a nil result is a hole), field "n" their count.
// An error of the callee, or one raised here, goes to the engine's lua_pcall like any error of the callee.
inline int Pack(lua_State* L)
{
	lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
	const int n = lua_gettop(L);
	luaL_checkstack(L, 3, "too many results to pack");
	lua_createtable(L, n, 1);
	lua_insert(L, 1);
	for (int i = n; i >= 1; --i) lua_rawseti(L, 1, i);
	lua_pushliteral(L, "n");
	lua_pushinteger(L, n);
	lua_rawset(L, 1);
	return 1;
}

// The stack holds the callee at the absolute index iCallee and its arguments above it: puts Pack below the callee.
// The engine is then called with one argument more (the callee) and for one result.
inline void Wrap(lua_State* L, int iCallee)
{
	lua_pushcfunction(L, Pack);
	lua_insert(L, iCallee);
}

// After the engine's call for one result succeeded: the table Pack made, at the absolute index iTable (the top),
// is replaced by the values it holds, in order. False, with the stack as it was, when the value there is not such a
// table or the stack cannot hold the values.
inline bool Unpack(lua_State* L, int iTable)
{
	if (lua_type(L, iTable) != LUA_TTABLE || !lua_checkstack(L, 2)) return false;
	lua_pushliteral(L, "n");
	lua_rawget(L, iTable);
	const bool counted = lua_type(L, -1) == LUA_TNUMBER;
	const int n = (int)lua_tointeger(L, -1);
	lua_pop(L, 1);
	if (!counted || n < 0 || !lua_checkstack(L, n + 1)) return false;
	for (int i = 1; i <= n; ++i) lua_rawgeti(L, iTable, i);
	lua_remove(L, iTable);
	return true;
}
}  // namespace ProxyLuaMultret

#endif
