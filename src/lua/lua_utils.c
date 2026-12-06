/* See LICENSE file for copyright and license details. */
#include <lua.h>
#include <lauxlib.h>

#include "../core.h"
#include "lua_utils.h"

static int
utils_sh(lua_State *L)
{
	const char *cmd = luaL_checkstring(L, 1);

	spawn(&(Arg){ .v = (const char *[]){ "/bin/sh", "-c", cmd, NULL } });
	return 0;
}

static int
richtext_escape(lua_State *L)
{
	luaL_gsub(L, luaL_checkstring(L, 1), "<", "<<");
	return 1;
}

int
luaopen_radium_utils(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "sh", utils_sh },
		{ NULL, NULL }
	};
	static const luaL_Reg richtext[] = {
		{ "escape", richtext_escape },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	luaL_newlib(L, richtext);
	lua_setfield(L, -2, "richtext");
	return 1;
}
