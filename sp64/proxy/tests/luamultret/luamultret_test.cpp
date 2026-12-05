// luamultret_test.cpp - unit test of proxy/src/proxy_luamultret.h: a kRtE_LuaCall that asks for every result
// (LUA_MULTRET) gets every result through the engine's CallFunction, with and without an error handler in the
// thread's globals. Against stock Lua 5.1.4 built from source. No game is started and nothing of the game is used:
// the engine's CallFunction is stood in for by EngineCallFunction below, written from the description in
// proxy_luamultret.h (it looks for the handler, puts it below the callee, calls lua_pcall, takes the handler off at
// the index -1 - nRet). The negative checks call it with LUA_MULTRET directly, as kRtE_LuaCall did before, and see
// the last result lost: that is the fault, and it shows the stand-in has it.
// Built and run by test_luamultret.py (MSVC x86 of VS 2022, and MSVC ASan with --asan). Prints
// "luamultret_test: N/M checks passed"; exit 0 only when all pass.
#include <stdio.h>
#include <string.h>
#include <string>

#include "proxy_luamultret.h"

extern "C" {
#include "lualib.h"
}

namespace
{
int g_checks = 0, g_failed = 0;
bool g_verbose = false;

void Check(const char* name, bool ok, const std::string& detail = std::string())
{
	++g_checks;
	if (!ok) ++g_failed;
	if (!ok || g_verbose)
		printf("%s %s%s%s\n", ok ? "ok  " : "FAIL", name, detail.empty() ? "" : "  -- ", detail.c_str());
}

// The engine's CallFunction, as far as the handler goes. Stack on entry: the callee, then nArgs arguments.
// On success the results are left; on an error the message and the handler are taken off and false is returned.
bool EngineCallFunction(lua_State* L, unsigned nArgs, unsigned nRet)
{
	int handler = 0;
	lua_getfield(L, LUA_GLOBALSINDEX, "quicktraceback");
	if (lua_type(L, -1) == LUA_TFUNCTION)
	{
		handler = lua_gettop(L) - 1 - (int)nArgs;
		lua_insert(L, handler);
	}
	else
	{
		lua_pop(L, 1);
		lua_getfield(L, LUA_GLOBALSINDEX, "debug");
		if (lua_type(L, -1) == LUA_TTABLE)
		{
			lua_getfield(L, -1, "traceback");
			if (lua_type(L, -1) == LUA_TFUNCTION)
			{
				lua_remove(L, -2);
				lua_pushvalue(L, -1);
				lua_setfield(L, LUA_GLOBALSINDEX, "quicktraceback");
				handler = lua_gettop(L) - 1 - (int)nArgs;
				lua_insert(L, handler);
			}
			else
				lua_pop(L, 2);
		}
		else
			lua_pop(L, 1);
	}
	if (lua_pcall(L, (int)nArgs, (int)nRet, handler) != 0)
	{
		lua_pop(L, handler ? 2 : 1);
		return false;
	}
	if (handler) lua_remove(L, -1 - (int)nRet);
	return true;
}

// The call as kRtE_LuaCall makes it for LUA_MULTRET: base is the stack top before the callee.
bool CallAll(lua_State* L, int base, unsigned nArgs)
{
	ProxyLuaMultret::Wrap(L, base + 1);
	return EngineCallFunction(L, nArgs + 1, 1) && ProxyLuaMultret::Unpack(L, base + 1);
}

// Pushes the global function `name` and nArgs integer arguments 1..nArgs.
void PushCall(lua_State* L, const char* name, int nArgs)
{
	lua_getfield(L, LUA_GLOBALSINDEX, name);
	for (int i = 1; i <= nArgs; ++i) lua_pushinteger(L, i);
}

std::string Exec(lua_State* L, const char* code)
{
	if (luaL_loadbuffer(L, code, strlen(code), "=setup") != 0 || lua_pcall(L, 0, 0, 0) != 0)
	{
		std::string err = lua_tostring(L, -1) ? lua_tostring(L, -1) : "?";
		lua_pop(L, 1);
		return err;
	}
	return std::string();
}

const char* const kFunctions =
	"function none() end\n"
	"function grid(size) return {Width = 180, Height = 90, WrapX = true, Size = size} end\n"
	"function three(a, b, c) return c, b, a end\n"
	"function holes() return 1, nil, 3, nil end\n"
	"function many() local t = {} for i = 1, 200 do t[i] = i * 2 end return unpack(t) end\n"
	"function fails() error('map script error') end\n";

// Every check once in a state with the handler (bHandler: debug.traceback is there, as in a game)
// and once without (debug = nil, no quicktraceback).
void Run(bool bHandler)
{
	const std::string tag = bHandler ? " [handler]" : " [no handler]";
	lua_State* L = luaL_newstate();
	luaL_openlibs(L);
	std::string err = Exec(L, kFunctions);
	if (!bHandler) err += Exec(L, "debug = nil quicktraceback = nil");
	Check(("set-up" + tag).c_str(), err.empty(), err);
	const int base = lua_gettop(L);

	// ---- negative: LUA_MULTRET given to the engine directly, as before the fix ----
	PushCall(L, "grid", 1);
	bool ok = EngineCallFunction(L, 1, (unsigned)LUA_MULTRET);
	if (bHandler)
		Check(("negative: a direct LUA_MULTRET call loses the table and leaves the handler" + tag).c_str(),
		      ok && lua_gettop(L) == base + 1 && lua_type(L, -1) == LUA_TFUNCTION);
	else
		Check(("a direct LUA_MULTRET call keeps the table when there is no handler" + tag).c_str(),
		      ok && lua_gettop(L) == base + 1 && lua_type(L, -1) == LUA_TTABLE);
	lua_settop(L, base);
	PushCall(L, "three", 3);
	ok = EngineCallFunction(L, 3, (unsigned)LUA_MULTRET);
	if (bHandler)
		Check(("negative: a direct LUA_MULTRET call of three results gives the handler and the first two" + tag).c_str(),
		      ok && lua_gettop(L) == base + 3 && lua_type(L, base + 1) == LUA_TFUNCTION &&
		      lua_tointeger(L, base + 2) == 3 && lua_tointeger(L, base + 3) == 2);
	else
		Check(("a direct LUA_MULTRET call of three results keeps them when there is no handler" + tag).c_str(),
		      ok && lua_gettop(L) == base + 3 && lua_tointeger(L, base + 1) == 3 && lua_tointeger(L, base + 3) == 1);
	lua_settop(L, base);

	// ---- a fixed result count was never affected ----
	PushCall(L, "grid", 1);
	ok = EngineCallFunction(L, 1, 1);
	Check(("a call for one result returns the table" + tag).c_str(),
	      ok && lua_gettop(L) == base + 1 && lua_type(L, -1) == LUA_TTABLE);
	lua_settop(L, base);

	// ---- the fix ----
	PushCall(L, "grid", 1);
	ok = CallAll(L, base, 1);
	bool fields = false;
	if (ok && lua_gettop(L) == base + 1 && lua_type(L, -1) == LUA_TTABLE)
	{
		lua_getfield(L, -1, "Width");
		lua_getfield(L, -2, "Height");
		lua_getfield(L, -3, "Size");
		fields = lua_tointeger(L, -3) == 180 && lua_tointeger(L, -2) == 90 && lua_tointeger(L, -1) == 1;
		lua_pop(L, 3);
	}
	Check(("one table result arrives, with its fields and the argument it was given" + tag).c_str(), fields);
	lua_settop(L, base);

	PushCall(L, "none", 0);
	ok = CallAll(L, base, 0);
	Check(("no result: nothing is left on the stack" + tag).c_str(), ok && lua_gettop(L) == base);
	lua_settop(L, base);

	PushCall(L, "three", 3);
	ok = CallAll(L, base, 3);
	Check(("three results arrive in order" + tag).c_str(),
	      ok && lua_gettop(L) == base + 3 && lua_tointeger(L, base + 1) == 3 && lua_tointeger(L, base + 2) == 2 &&
	      lua_tointeger(L, base + 3) == 1);
	lua_settop(L, base);

	PushCall(L, "holes", 0);
	ok = CallAll(L, base, 0);
	Check(("nil results keep their places, the last one too" + tag).c_str(),
	      ok && lua_gettop(L) == base + 4 && lua_tointeger(L, base + 1) == 1 && lua_isnil(L, base + 2) &&
	      lua_tointeger(L, base + 3) == 3 && lua_isnil(L, base + 4));
	lua_settop(L, base);

	PushCall(L, "many", 0);
	ok = CallAll(L, base, 0);
	Check(("200 results arrive" + tag).c_str(),
	      ok && lua_gettop(L) == base + 200 && lua_tointeger(L, base + 1) == 2 && lua_tointeger(L, base + 200) == 400);
	lua_settop(L, base);

	PushCall(L, "fails", 0);
	ok = CallAll(L, base, 0);
	Check(("an error of the callee fails the call and leaves the stack as before it" + tag).c_str(),
	      !ok && lua_gettop(L) == base);
	lua_settop(L, base);

	// ---- Unpack refuses what Pack did not make ----
	lua_pushinteger(L, 7);
	Check(("Unpack refuses a value that is not a table" + tag).c_str(),
	      !ProxyLuaMultret::Unpack(L, base + 1) && lua_gettop(L) == base + 1);
	lua_settop(L, base);
	lua_newtable(L);
	Check(("Unpack refuses a table without a count" + tag).c_str(),
	      !ProxyLuaMultret::Unpack(L, base + 1) && lua_gettop(L) == base + 1);
	lua_settop(L, base);
	lua_close(L);
}
}  // namespace

int main(int argc, char** argv)
{
	g_verbose = argc > 1 && strcmp(argv[1], "-v") == 0;
	Run(true);
	Run(false);
	printf("luamultret_test: %d/%d checks passed\n", g_checks - g_failed, g_checks);
	return g_failed ? 1 : 0;
}
