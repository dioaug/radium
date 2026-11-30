/* See LICENSE file for copyright and license details. */
#include <math.h>
#include <stdio.h>
#include <lua.h>
#include <lauxlib.h>

#include "../layouts.h"
#include "../ui/errors.h"
#include "lua.h"
#include "lua_layouts.h"

static int
layouts_set(lua_State *L)
{
	const Layout *l = getlayout(luaL_checkstring(L, 1));

	if (selmon && l && !rlua_loading())
		setlayout(&(Arg){ .v = l });
	return 0;
}

void
rlua_layouts_check(lua_State *L)
{
	const Layout *l;
	unsigned int i;
	int base = lua_gettop(L);

	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
	if (lua_getfield(L, -1, "radium") == LUA_TTABLE) {
		lua_pushliteral(L, "preferences");
		if (lua_rawget(L, -2) == LUA_TTABLE) {
			lua_pushliteral(L, "defaultlayout");
			if (lua_rawget(L, -2) == LUA_TSTRING) {
				if ((l = getlayout(lua_tostring(L, -1))))
					defaultlayout = l;
				else
					ui_errors_add(NULL, "Cannot use the layout **%s** as the default layout, no layout has that id", lua_tostring(L, -1));
			} else if (!lua_isnil(L, -1))
				ui_errors_add(NULL, "**radium.preferences.defaultlayout** must be a string, got %s", luaL_typename(L, -1));
		} else if (!lua_isnil(L, -1))
			ui_errors_add(NULL, "**radium.preferences** must be a table, got %s", luaL_typename(L, -1));
	}
	lua_settop(L, base);
	for (i = 0; i < ntags; i++)
		if (tags[i].layout && !getlayout(tags[i].layout))
			ui_errors_add(NULL, "Cannot use the layout **%s** on tag **%s**, no layout has that id", tags[i].layout, tags[i].id);
}

static int
coord(lua_Number v)
{
	return lround(MAX(-32768.0, MIN(v, 32767.0)));
}

static int
getgeometry(lua_State *L, int *x, int *y, int *w, int *h)
{
	static const char *keys[] = { "x", "y", "width", "height" };
	lua_Number v[LENGTH(keys)];
	unsigned int i;
	int ok = lua_istable(L, -1);

	for (i = 0; ok && i < LENGTH(keys); i++) {
		lua_pushstring(L, keys[i]);
		ok = lua_rawget(L, -2) == LUA_TNUMBER;
		v[i] = lua_tonumber(L, -1);
		ok = ok && isfinite(v[i]);
		lua_pop(L, 1);
	}
	if (!ok)
		return 0;
	*x = coord(v[0]);
	*y = coord(v[1]);
	*w = coord(v[0] + v[2]) - *x;
	*h = coord(v[1] + v[3]) - *y;
	return 1;
}

static void
layout_arrange(Monitor *m)
{
	static int arranging;
	lua_State *L = rlua_state();
	const Layout *l = m->lt[m->sellt];
	int base, i, n = 0, x, y, w, h;
	Client *c;

	for (c = nexttiled(m->clients); c; c = nexttiled(c->next))
		n++;
	if (!L || arranging || !n)
		return;
	base = lua_gettop(L);
	lua_pushcfunction(L, rlua_msghandler);
	if (lua_getfield(L, LUA_REGISTRYINDEX, LAYOUTS) != LUA_TTABLE
	|| lua_getfield(L, -1, l->id) != LUA_TFUNCTION) {
		lua_settop(L, base);
		return;
	}
	lua_pushinteger(L, n);
	lua_pushinteger(L, m->ww);
	lua_pushinteger(L, m->wh);
	arranging = 1;
	if (lua_pcall(L, 3, 1, base + 1) != LUA_OK)
		fprintf(stderr, "radium: %s\n", lua_tostring(L, -1));
	else if (!lua_istable(L, -1))
		fprintf(stderr, "radium: the layout %s returned %s instead of a table\n", l->id, luaL_typename(L, -1));
	else
		for (i = 1, c = nexttiled(m->clients); c; c = nexttiled(c->next), i++) {
			lua_rawgeti(L, -1, i);
			if (getgeometry(L, &x, &y, &w, &h))
				resizetiled(c, m->wx + x, m->wy + y, w, h);
			else
				fprintf(stderr, "radium: the layout %s gave window number %d an invalid geometry\n", l->id, i);
			lua_pop(L, 1);
		}
	arranging = 0;
	lua_settop(L, base);
}

void
rlua_layouts_set(lua_State *L, int idx)
{
	const char *at, *id, *name, *symbol;
	int i, n, funcs, idtype, nametype, symboltype;

	idx = lua_absindex(L, idx);
	if (!lua_istable(L, idx))
		luaL_error(L, "radium.layouts must be a table, got %s", luaL_typename(L, idx));
	at = rlua_where(L);
	if (!rlua_loading()) {
		ui_errors_add(at, "Cannot create layouts after radium started, create them in the config");
		lua_pop(L, 1);
		return;
	}
	clearlayouts();
	lua_newtable(L);
	funcs = lua_gettop(L);
	n = lua_rawlen(L, idx);
	for (i = 1; i <= n; i++) {
		lua_settop(L, funcs);
		if (lua_rawgeti(L, idx, i) != LUA_TTABLE) {
			ui_errors_add(at, "Failed to create layout number %d, it isn't a table", i);
			continue;
		}
		idtype = lua_getfield(L, funcs + 1, "id");
		nametype = lua_getfield(L, funcs + 1, "name");
		symboltype = lua_getfield(L, funcs + 1, "symbol");
		lua_rawgeti(L, funcs + 1, 1);
		id = idtype == LUA_TSTRING ? lua_tostring(L, funcs + 2) : NULL;
		name = nametype == LUA_TSTRING ? lua_tostring(L, funcs + 3) : id;
		symbol = symboltype == LUA_TSTRING ? lua_tostring(L, funcs + 4) : name;
		if (idtype == LUA_TNIL)
			ui_errors_add(at, "Failed to create layout number %d, it has no **id**", i);
		else if (!id || !id[0])
			ui_errors_add(at, "Failed to create layout number %d, its **id** must be a non-empty string", i);
		else if (nametype != LUA_TNIL && nametype != LUA_TSTRING)
			ui_errors_add(at, "Failed to create layout **%s**, its **name** must be a string", id);
		else if (symboltype != LUA_TNIL && symboltype != LUA_TSTRING)
			ui_errors_add(at, "Failed to create layout **%s**, its **symbol** must be a string", id);
		else if (!lua_isfunction(L, funcs + 5))
			ui_errors_add(at, "Failed to create layout **%s**, it has no function", id);
		else if (!addlayout(id, name, symbol, layout_arrange))
			ui_errors_add(at, "Failed to create layout **%s**, another layout has the same id", id);
		else {
			lua_pushvalue(L, funcs + 5);
			lua_setfield(L, funcs, id);
		}
	}
	lua_settop(L, funcs);
	lua_setfield(L, LUA_REGISTRYINDEX, LAYOUTS);
	lua_pop(L, 1);
}

int
luaopen_radium_layouts(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "set", layouts_set },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	return 1;
}
