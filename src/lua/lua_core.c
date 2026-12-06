/* See LICENSE file for copyright and license details. */
#include <string.h>
#include <lua.h>
#include <lauxlib.h>

#include "../draw.h"
#include "../ui/errors.h"
#include "lua.h"
#include "lua_bar.h"
#include "lua_core.h"
#include "lua_keybinds.h"
#include "lua_layouts.h"
#include "lua_modes.h"
#include "lua_scratchpads.h"
#include "lua_theme.h"
#include "lua_windows.h"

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

static int
radium_loadfonts(lua_State *L)
{
	int i, n = lua_gettop(L);
	const char *at;

	for (i = 1; i <= n; i++)
		luaL_checkstring(L, i);
	at = rlua_where(L);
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

static int
radium_quit(lua_State *L)
{
	if (!rlua_loading())
		quit(&(Arg){0});
	return 0;
}

static int
radium_reload(lua_State *L)
{
	if (!rlua_loading())
		reload(&(Arg){0});
	return 0;
}

static int
radium_newindex(lua_State *L)
{
	const char *key = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";

	if (!strcmp(key, "bar"))
		rlua_bar_set(L, 3);
	else if (!strcmp(key, "keybinds"))
		rlua_keybinds_set(L, 3);
	else if (!strcmp(key, "layouts"))
		rlua_layouts_set(L, 3);
	else if (!strcmp(key, "scratchpads"))
		rlua_scratchpads_set(L, 3);
	else if (!strcmp(key, "theme"))
		rlua_theme_set(L, 3);
	else
		lua_rawset(L, 1);
	return 0;
}

int
luaopen_radium(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "on_startup", radium_onstartup },
		{ "load_fonts", radium_loadfonts },
		{ "quit", radium_quit },
		{ "reload", radium_reload },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	luaL_requiref(L, "radium.modes", luaopen_radium_modes, 0);
	lua_setfield(L, -2, "modes");
	luaL_requiref(L, "radium.windows", luaopen_radium_windows, 0);
	lua_setfield(L, -2, "windows");
	lua_newtable(L);
	lua_setfield(L, -2, "preferences");
	lua_createtable(L, 0, 2);
	lua_createtable(L, 0, 5);
	luaL_requiref(L, "radium.bar", luaopen_radium_bar, 0);
	lua_setfield(L, -2, "bar");
	luaL_requiref(L, "radium.keybinds", luaopen_radium_keybinds, 0);
	lua_setfield(L, -2, "keybinds");
	luaL_requiref(L, "radium.layouts", luaopen_radium_layouts, 0);
	lua_setfield(L, -2, "layouts");
	luaL_requiref(L, "radium.scratchpads", luaopen_radium_scratchpads, 0);
	lua_setfield(L, -2, "scratchpads");
	luaL_requiref(L, "radium.theme", luaopen_radium_theme, 0);
	lua_setfield(L, -2, "theme");
	lua_setfield(L, -2, "__index");
	lua_pushcfunction(L, radium_newindex);
	lua_setfield(L, -2, "__newindex");
	lua_setmetatable(L, -2);
	return 1;
}
