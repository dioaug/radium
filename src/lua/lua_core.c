/* See LICENSE file for copyright and license details. */
#include <string.h>
#include <lua.h>
#include <lauxlib.h>

#include "../draw.h"
#include "../ui/errors.h"
#include "lua.h"
#include "lua_core.h"

static int
radium_onstartup(lua_State *L)
{
	int i, n = lua_gettop(L);

	for (i = 1; i <= n; i++)
		luaL_checktype(L, i, LUA_TFUNCTION);
	lua_getfield(L, LUA_REGISTRYINDEX, STARTUP);
	for (i = 1; i <= n; i++) {
		lua_pushvalue(L, i);
		lua_rawseti(L, -2, lua_rawlen(L, -2) + 1);
	}
	return 0;
}

static const char *
where(lua_State *L)
{
	lua_Debug ar;
	const char *file;

	if (!lua_getstack(L, 1, &ar) || !lua_getinfo(L, "Sl", &ar) || ar.currentline <= 0)
		return NULL;
	file = strrchr(ar.short_src, '/');
	return lua_pushfstring(L, "%s:%d", file ? file + 1 : ar.short_src, ar.currentline);
}

static int
radium_loadfonts(lua_State *L)
{
	int i, n = lua_gettop(L);
	const char *at;

	for (i = 1; i <= n; i++)
		luaL_checkstring(L, i);
	at = where(L);
	for (i = 1; i <= n; i++) {
		if (lua_tostring(L, i)[0] == '/')
			lua_pushvalue(L, i);
		else {
			lua_getfield(L, LUA_REGISTRYINDEX, CONFIGDIR);
			lua_pushvalue(L, i);
			lua_concat(L, 2);
		}
		if (!drw_font_add(lua_tostring(L, -1)))
			ui_errors_add(at, "Cannot load font **%s**", lua_tostring(L, i));
		lua_pop(L, 1);
	}
	return 0;
}

int
luaopen_radium(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "on_startup", radium_onstartup },
		{ "load_fonts", radium_loadfonts },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	return 1;
}
