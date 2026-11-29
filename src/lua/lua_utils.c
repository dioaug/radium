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

int
luaopen_radium_utils(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "sh", utils_sh },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	return 1;
}
