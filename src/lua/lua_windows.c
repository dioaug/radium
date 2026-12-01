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
selected_focusdir(lua_State *L)
{
	int dir = direction(L);

	if (selmon && dir >= 0)
		focusdir(&(Arg){ .i = dir });
	return 0;
}

static int
selected_placedir(lua_State *L)
{
	int dir = direction(L);

	if (selmon && dir >= 0)
		placedir(&(Arg){ .i = dir });
	return 0;
}

static int
selected_kill(lua_State *L)
{
	if (selmon)
		killclient(&(Arg){0});
	return 0;
}

static int
selected_togglefloating(lua_State *L)
{
	if (selmon)
		togglefloating(&(Arg){0});
	return 0;
}

static int
selected_togglefullscreen(lua_State *L)
{
	if (selmon)
		togglefullscr(&(Arg){0});
	return 0;
}

static int
selected_movetotag(lua_State *L)
{
	int i = tagindex(luaL_checkstring(L, 1));

	if (selmon && i >= 0)
		tag(&(Arg){ .ui = 1 << i });
	return 0;
}

static int
selected_toggletag(lua_State *L)
{
	int i = tagindex(luaL_checkstring(L, 1));

	if (selmon && i >= 0)
		toggletag(&(Arg){ .ui = 1 << i });
	return 0;
}

int
luaopen_radium_windows(lua_State *L)
{
	static const luaL_Reg selected[] = {
		{ "focusdir", selected_focusdir },
		{ "placedir", selected_placedir },
		{ "kill", selected_kill },
		{ "togglefloating", selected_togglefloating },
		{ "togglefullscreen", selected_togglefullscreen },
		{ "movetotag", selected_movetotag },
		{ "toggletag", selected_toggletag },
		{ NULL, NULL }
	};

	lua_newtable(L);
	luaL_newlib(L, selected);
	lua_setfield(L, -2, "selected");
	return 1;
}
