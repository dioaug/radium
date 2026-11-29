/* See LICENSE file for copyright and license details. */
#include <strings.h>
#include <lua.h>
#include <lauxlib.h>

#include "../core.h"
#include "lua_windows.h"

static int
direction(lua_State *L)
{
	static const char *names[] = { "left", "right", "up", "down" };
	const char *name = luaL_checkstring(L, 1);
	unsigned int i;

	for (i = 0; i < LENGTH(names); i++)
		if (!strcasecmp(name, names[i]))
			return i;
	return -1;
}

static int
runfocusdir(lua_State *L)
{
	int dir = lua_tointeger(L, lua_upvalueindex(1));

	if (selmon && dir >= 0)
		focusdir(&(Arg){ .i = dir });
	return 0;
}

static int
runplacedir(lua_State *L)
{
	int dir = lua_tointeger(L, lua_upvalueindex(1));

	if (selmon && dir >= 0)
		placedir(&(Arg){ .i = dir });
	return 0;
}

static int
runkill(lua_State *L)
{
	if (selmon)
		killclient(&(Arg){0});
	return 0;
}

static int
selected_focusdir(lua_State *L)
{
	lua_pushinteger(L, direction(L));
	lua_pushcclosure(L, runfocusdir, 1);
	return 1;
}

static int
selected_placedir(lua_State *L)
{
	lua_pushinteger(L, direction(L));
	lua_pushcclosure(L, runplacedir, 1);
	return 1;
}

static int
selected_kill(lua_State *L)
{
	lua_pushcfunction(L, runkill);
	return 1;
}

int
luaopen_radium_windows(lua_State *L)
{
	static const luaL_Reg selected[] = {
		{ "focusdir", selected_focusdir },
		{ "placedir", selected_placedir },
		{ "kill", selected_kill },
		{ NULL, NULL }
	};

	lua_newtable(L);
	luaL_newlib(L, selected);
	lua_setfield(L, -2, "selected");
	return 1;
}
