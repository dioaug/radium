/* See LICENSE file for copyright and license details. */
#include <limits.h>
#include <string.h>
#include <strings.h>
#include <lua.h>
#include <lauxlib.h>

#include "../core.h"
#include "../compositor/compositor.h"
#include "../config.h"
#include "../layouts.h"
#include "../ui/errors.h"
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
selected_resize(lua_State *L)
{
	int dir = direction(L);

	if (selmon && selmon->sel && dir >= 0)
		resizetowards(selmon->sel, dir, resizestep);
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

void
rlua_windows_preferences(lua_State *L)
{
	lua_Integer step = defaultresizestep;
	int base = lua_gettop(L), isint, composite = 1, backend = CompositorGLX;
	const char *name;

	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
	if (lua_getfield(L, -1, "radium") == LUA_TTABLE) {
		lua_pushliteral(L, "preferences");
		if (lua_rawget(L, -2) == LUA_TTABLE) {
			lua_pushliteral(L, "compositor");
			if (lua_rawget(L, -2) == LUA_TTABLE) {
				lua_pushliteral(L, "enabled");
				if (lua_rawget(L, -2) == LUA_TBOOLEAN)
					composite = lua_toboolean(L, -1);
				else if (!lua_isnil(L, -1))
					ui_errors_add(NULL, "**radium.preferences.compositor.enabled** must be true or false, got %s", luaL_typename(L, -1));
				lua_pop(L, 1);
				lua_pushliteral(L, "backend");
				if (lua_rawget(L, -2) == LUA_TSTRING) {
					name = lua_tostring(L, -1);
					if (!strcmp(name, "egl"))
						backend = CompositorEGL;
					else if (strcmp(name, "glx"))
						ui_errors_add(NULL, "Cannot use **%s** as **radium.preferences.compositor.backend**, it must be \"glx\" or \"egl\"", name);
				} else if (!lua_isnil(L, -1))
					ui_errors_add(NULL, "**radium.preferences.compositor.backend** must be \"glx\" or \"egl\", got %s", luaL_typename(L, -1));
				lua_pop(L, 1);
			} else if (!lua_isnil(L, -1))
				ui_errors_add(NULL, "**radium.preferences.compositor** must be a table, got %s", luaL_typename(L, -1));
			lua_pop(L, 1);
			lua_pushliteral(L, "windows");
			if (lua_rawget(L, -2) == LUA_TTABLE) {
				lua_pushliteral(L, "resizestep");
				if (lua_rawget(L, -2) != LUA_TNIL) {
					step = lua_tointegerx(L, -1, &isint);
					if (lua_type(L, -1) != LUA_TNUMBER || !isint || step <= 0 || step > INT_MAX) {
						ui_errors_add(NULL, "**radium.preferences.windows.resizestep** must be a positive integer");
						step = defaultresizestep;
					}
				}
			} else if (!lua_isnil(L, -1))
				ui_errors_add(NULL, "**radium.preferences.windows** must be a table, got %s", luaL_typename(L, -1));
		}
	}
	lua_settop(L, base);
	resizestep = step;
	compositing = composite;
	compositorbackend = backend;
}

int
luaopen_radium_windows(lua_State *L)
{
	static const luaL_Reg selected[] = {
		{ "focusdir", selected_focusdir },
		{ "placedir", selected_placedir },
		{ "resize", selected_resize },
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
