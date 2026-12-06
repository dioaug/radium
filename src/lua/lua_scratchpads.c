/* See LICENSE file for copyright and license details. */
#include <lua.h>
#include <lauxlib.h>

#include "../layouts.h"
#include "../scratchpads.h"
#include "../ui/errors.h"
#include "../ui/styles.h"
#include "lua.h"
#include "lua_scratchpads.h"

static int
scratchpads_toggle(lua_State *L)
{
	const char *id = luaL_checkstring(L, 1);
	int i;

	if (rlua_loading() || !selmon)
		return 0;
	if ((i = scratchpadindex(id)) < 0)
		ui_errors_add(rlua_where(L), "Cannot toggle the scratchpad **%s**, no scratchpad has that id", id);
	else
		togglescratchpad(i);
	return 0;
}

static void
getbool(lua_State *L, int t, const char *key, int *v, const char *at, const char *id, const char *name)
{
	int type = lua_getfield(L, t, key);

	if (type == LUA_TBOOLEAN)
		*v = lua_toboolean(L, -1);
	else if (type != LUA_TNIL)
		ui_errors_add(at, "The **%s** of scratchpad **%s** must be a boolean, got %s", name, id, luaL_typename(L, -1));
	lua_pop(L, 1);
}

static void
getsize(lua_State *L, int t, const char *key, int *v, const char *at, const char *id)
{
	lua_Number n;
	int type = lua_getfield(L, t, key);

	n = lua_tonumber(L, -1);
	if (type == LUA_TNUMBER && n >= 1 && n <= 65535)
		*v = (int)n;
	else if (type != LUA_TNIL)
		ui_errors_add(at, "The **%s** of scratchpad **%s** must be a number of pixels from 1 to 65535", key, id);
	lua_pop(L, 1);
}

static const char *
getstring(lua_State *L, int t, const char *key, const char *at, const char *id)
{
	int type = lua_getfield(L, t, key);

	if (type == LUA_TSTRING)
		return lua_tostring(L, -1);
	if (type != LUA_TNIL)
		ui_errors_add(at, "The **%s** of scratchpad **%s** must be a string, got %s", key, id, luaL_typename(L, -1));
	return NULL;
}

static void
getconfig(lua_State *L, int t, Scratchpad *s, const char *at)
{
	const char *v;
	int base = lua_gettop(L);

	getbool(L, t, "locked", &s->locked, at, s->id, "locked");
	getbool(L, t, "fullscreen", &s->fullscreen, at, s->id, "fullscreen");
	getsize(L, t, "maxwidth", &s->maxwidth, at, s->id);
	getsize(L, t, "maxheight", &s->maxheight, at, s->id);
	s->layout = (char *)getstring(L, t, "layout", at, s->id);
	if ((v = getstring(L, t, "mode", at, s->id)) && !(s->mode = getmode(v)))
		ui_errors_add(at, "Cannot use the mode **%s** on scratchpad **%s**, no mode has that id", v, s->id);
	if (lua_getfield(L, t, "overlay") == LUA_TTABLE) {
		t = lua_gettop(L);
		getbool(L, t, "enabled", &s->overlay, at, s->id, "overlay.enabled");
		getbool(L, t, "closeonclick", &s->closeonclick, at, s->id, "overlay.closeonclick");
		if (lua_getfield(L, t, "color") == LUA_TSTRING) {
			if (!ui_styles_color(lua_tostring(L, -1), &s->overlaycolor)) {
				ui_errors_add(at, "Cannot use **%s** as the overlay color of scratchpad **%s**, it isn't a #rgb, #rgba, #rrggbb or #rrggbbaa color", lua_tostring(L, -1), s->id);
				ui_styles_color("#00000099", &s->overlaycolor);
			}
		} else if (!lua_isnil(L, -1))
			ui_errors_add(at, "The **overlay.color** of scratchpad **%s** must be a string, got %s", s->id, luaL_typename(L, -1));
	} else if (!lua_isnil(L, -1))
		ui_errors_add(at, "The **overlay** of scratchpad **%s** must be a table, got %s", s->id, luaL_typename(L, -1));
	lua_settop(L, base);
}

static int
getprograms(lua_State *L, int t, const char **programs, unsigned int *n)
{
	unsigned int i, len;

	*n = 0;
	if (lua_type(L, t) == LUA_TSTRING) {
		programs[(*n)++] = lua_tostring(L, t);
		return 1;
	}
	if (!lua_istable(L, t) || !(len = lua_rawlen(L, t)) || len > MAXSCRATCHPADPROGRAMS)
		return 0;
	for (i = 1; i <= len; i++) {
		if (lua_rawgeti(L, t, i) != LUA_TSTRING)
			return 0;
		programs[(*n)++] = lua_tostring(L, -1);
		lua_pop(L, 1);
	}
	return 1;
}

void
rlua_scratchpads_set(lua_State *L, int idx)
{
	const char *programs[MAXSCRATCHPADPROGRAMS], *at;
	Scratchpad s;
	int i, n, base, idtype;

	idx = lua_absindex(L, idx);
	at = rlua_where(L);
	if (!rlua_loading()) {
		ui_errors_add(at, "Cannot set **radium.scratchpads** after radium started, set it in the config");
		return;
	}
	if (!lua_istable(L, idx))
		luaL_error(L, "radium.scratchpads must be a table, got %s", luaL_typename(L, idx));
	clearscratchpads();
	n = lua_rawlen(L, idx);
	base = lua_gettop(L);
	for (i = 1; i <= n; i++) {
		lua_settop(L, base);
		if (lua_rawgeti(L, idx, i) != LUA_TTABLE) {
			ui_errors_add(at, "Failed to create scratchpad number %d, it isn't a table", i);
			continue;
		}
		s = (Scratchpad){ .overlay = 1, .closeonclick = 1 };
		ui_styles_color("#00000099", &s.overlaycolor);
		lua_rawgeti(L, base + 1, 1);
		if (!getprograms(L, base + 2, programs, &s.nprograms)) {
			ui_errors_add(at, "Failed to create scratchpad number %d, its first item must be a program or a list of up to %d programs (strings)", i, MAXSCRATCHPADPROGRAMS);
			continue;
		}
		s.programs = (char **)programs;
		idtype = lua_getfield(L, base + 1, "id");
		if (idtype == LUA_TNIL) {
			ui_errors_add(at, "Failed to create scratchpad number %d, it has no **id**", i);
			continue;
		}
		if (idtype != LUA_TSTRING || !(s.id = (char *)lua_tostring(L, -1))[0]) {
			ui_errors_add(at, "Failed to create scratchpad number %d, its **id** must be a non-empty string", i);
			continue;
		}
		if (lua_getfield(L, base + 1, "config") == LUA_TTABLE)
			getconfig(L, lua_gettop(L), &s, at);
		else if (!lua_isnil(L, -1))
			ui_errors_add(at, "The **config** of scratchpad **%s** must be a table, got %s", s.id, luaL_typename(L, -1));
		if (scratchpadindex(s.id) >= 0)
			ui_errors_add(at, "Failed to create scratchpad **%s**, another scratchpad has the same id", s.id);
		else if (!addscratchpad(&s))
			ui_errors_add(at, "Failed to create scratchpad **%s**, radium can't have more than %d scratchpads", s.id, MAXSCRATCHPADS);
	}
	lua_settop(L, base - 1);
}

void
rlua_scratchpads_check(void)
{
	unsigned int i;

	for (i = 0; i < nscratchpads; i++)
		if (scratchpads[i].layout && !getlayout(scratchpads[i].layout))
			ui_errors_add(NULL, "Cannot use the layout **%s** on scratchpad **%s**, no layout has that id", scratchpads[i].layout, scratchpads[i].id);
}

int
luaopen_radium_scratchpads(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "toggle", scratchpads_toggle },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	return 1;
}
