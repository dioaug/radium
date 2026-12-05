/* See LICENSE file for copyright and license details. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include "../ui/errors.h"
#include "../util.h"
#include "lua.h"
#include "lua_core.h"
#include "lua_keybinds.h"
#include "lua_layouts.h"
#include "lua_windows.h"
#include "lua_utils.h"

static lua_State *state;
static int loading;

/* Adds a traceback to the error message. */
int
rlua_msghandler(lua_State *L)
{
	luaL_traceback(L, L, luaL_tolstring(L, 1, NULL), 1);
	return 1;
}

/* Calls the function on top of the stack and pops it, printing its error if it fails. */
static void
call(lua_State *L)
{
	int base = lua_gettop(L);

	lua_pushcfunction(L, rlua_msghandler);
	lua_insert(L, base);
	if (lua_pcall(L, 0, 0, base) != LUA_OK)
		fprintf(stderr, "radium: %s\n", lua_tostring(L, -1));
	lua_settop(L, base - 1);
	rlua_keybinds_check();
}

const char *
rlua_where(lua_State *L)
{
	lua_Debug ar;
	const char *file;

	if (!lua_getstack(L, 1, &ar) || !lua_getinfo(L, "Sl", &ar) || ar.currentline <= 0) {
		lua_pushnil(L);
		return NULL;
	}
	file = strrchr(ar.short_src, '/');
	return lua_pushfstring(L, "%s:%d", file ? file + 1 : ar.short_src, ar.currentline);
}

static void
checkconfig(lua_State *L)
{
	rlua_layouts_check(L);
	rlua_keybinds_modkey(L);
	rlua_windows_preferences(L);
	rlua_keybinds_check();
}

static const char *
pushconfigpath(lua_State *L, const char *config)
{
	const char *dir, *path = NULL;

	if (config)
		return lua_pushstring(L, config);
	if ((dir = getenv("XDG_CONFIG_HOME")) && dir[0] == '/')
		path = lua_pushfstring(L, "%s/radium/init.lua", dir);
	else if ((dir = getenv("HOME")))
		path = lua_pushfstring(L, "%s/.config/radium/init.lua", dir);
	if (path && !access(path, F_OK))
		return path;
	if (path)
		lua_pop(L, 1);
	return lua_pushstring(L, DEFAULTCONFIG);
}

int
rlua_init(const char *config)
{
	const char *path, *slash, *dir;
	int ok;

	if (!(state = luaL_newstate()))
		die("radium: cannot create the Lua state");
	luaL_openlibs(state);
	lua_getglobal(state, "package");
	lua_getfield(state, -1, "path");
	lua_pushfstring(state, "%s;" LUALIBDIR "/?.lua;" LUALIBDIR "/?/init.lua", lua_tostring(state, -1));
	lua_setfield(state, -3, "path");
	luaL_requiref(state, "radium", luaopen_radium, 0);
	luaL_requiref(state, "radium.utils", luaopen_radium_utils, 0);
	lua_newtable(state);
	lua_setfield(state, LUA_REGISTRYINDEX, STARTUP);
	lua_settop(state, 0);
	if (luaL_dostring(state, "require(\"radium\").theme = require(\"radium.themes.default\")()") != LUA_OK)
		ui_errors_add(NULL, "%s", lua_tostring(state, -1));
	lua_settop(state, 0);

	if (!(path = pushconfigpath(state, config))) {
		checkconfig(state);
		return 1;
	}
	if ((slash = strrchr(path, '/')))
		dir = lua_pushlstring(state, path, slash - path + 1);
	else
		dir = lua_pushliteral(state, "./");
	lua_getglobal(state, "package");
	lua_getfield(state, -1, "path");
	lua_pushfstring(state, "%s?.lua;%s?/init.lua;%s", dir, dir, lua_tostring(state, -1));
	lua_setfield(state, -3, "path");
	lua_pop(state, 2);
	lua_setfield(state, LUA_REGISTRYINDEX, CONFIGDIR);
	loading = 1;
	if (!(ok = luaL_loadfile(state, path) == LUA_OK && lua_pcall(state, 0, 0, 0) == LUA_OK))
		ui_errors_add(NULL, "%s", lua_tostring(state, -1));
	loading = 0;
	lua_settop(state, 0);
	checkconfig(state);
	return ok;
}

int
rlua_check(const char *config)
{
	const char *path;
	int ok, base = lua_gettop(state);

	if (!(path = pushconfigpath(state, config)))
		return 1;
	if (!(ok = luaL_loadfile(state, path) == LUA_OK))
		ui_errors_add(NULL, "%s", lua_tostring(state, -1));
	lua_settop(state, base);
	return ok;
}

char *
rlua_configpath(const char *config)
{
	const char *path;
	char *copy = NULL;
	int base = lua_gettop(state);

	if ((path = pushconfigpath(state, config)) && !(copy = strdup(path)))
		die("strdup:");
	lua_settop(state, base);
	return copy;
}

int
rlua_loading(void)
{
	return loading;
}

lua_State *
rlua_state(void)
{
	return state;
}

void
rlua_startup(void)
{
	lua_Integer i;

	lua_getfield(state, LUA_REGISTRYINDEX, STARTUP);
	for (i = 1; i <= (lua_Integer)lua_rawlen(state, -1); i++) {
		lua_rawgeti(state, -1, i);
		call(state);
	}
	lua_pop(state, 1);
}

void
rlua_keybind(const Arg *arg)
{
	lua_getfield(state, LUA_REGISTRYINDEX, KEYBINDS);
	lua_rawgeti(state, -1, arg->i);
	call(state);
	lua_pop(state, 1);
}

void
rlua_boundkeybind(const Arg *arg)
{
	lua_getfield(state, LUA_REGISTRYINDEX, BOUNDKEYBINDS);
	lua_rawgeti(state, -1, arg->i);
	lua_rawgeti(state, -1, 1);
	call(state);
	lua_pop(state, 2);
}

void
rlua_callref(int ref)
{
	lua_rawgeti(state, LUA_REGISTRYINDEX, ref);
	call(state);
}

char *
rlua_calltext(int ref)
{
	char *text = NULL;
	int base = lua_gettop(state);

	lua_pushcfunction(state, rlua_msghandler);
	lua_rawgeti(state, LUA_REGISTRYINDEX, ref);
	if (lua_pcall(state, 0, 1, base + 1) != LUA_OK)
		fprintf(stderr, "radium: %s\n", lua_tostring(state, -1));
	else
		text = strdup(lua_isstring(state, -1) ? lua_tostring(state, -1) : "");
	lua_settop(state, base);
	return text;
}

void
rlua_unref(int ref)
{
	luaL_unref(state, LUA_REGISTRYINDEX, ref);
}

void
rlua_cleanup(void)
{
	lua_close(state);
	state = NULL;
}
