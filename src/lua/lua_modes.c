/* See LICENSE file for copyright and license details. */
#include <lua.h>
#include <lauxlib.h>

#include "../layouts.h"
#include "lua.h"
#include "lua_modes.h"

static int
modes_toggle(lua_State *L)
{
	const Layout *m = getmode(luaL_checkstring(L, 1));

	if (selmon && m && !rlua_loading())
		togglemode(&(Arg){ .v = m });
	return 0;
}

int
luaopen_radium_modes(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "toggle", modes_toggle },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	return 1;
}
