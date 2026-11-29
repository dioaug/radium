/* See LICENSE file for copyright and license details. */
#include <strings.h>
#include <lua.h>
#include <lauxlib.h>
#include <xkbcommon/xkbcommon.h>

#include "../ui/errors.h"
#include "../../lib/dynarray/dynarray.h"
#include "lua.h"
#include "lua_keybinds.h"

static const struct {
	const char *name;
	unsigned int mask;
} modifiers[] = {
	{ "shift", ShiftMask },
	{ "control", ControlMask },
	{ "mod1", Mod1Mask },
	{ "mod2", Mod2Mask },
	{ "mod3", Mod3Mask },
	{ "mod4", Mod4Mask },
	{ "mod5", Mod5Mask },
};

static const char *
badmodifier(lua_State *L, int idx, unsigned int *mod)
{
	lua_Integer i, n = lua_rawlen(L, idx);
	unsigned int m;

	*mod = 0;
	for (i = 1; i <= n; i++) {
		lua_rawgeti(L, idx, i);
		for (m = 0; m < LENGTH(modifiers); m++)
			if (lua_type(L, -1) == LUA_TSTRING && !strcasecmp(lua_tostring(L, -1), modifiers[m].name))
				break;
		if (m == LENGTH(modifiers))
			return luaL_tolstring(L, -1, NULL);
		*mod |= modifiers[m].mask;
		lua_pop(L, 1);
	}
	return NULL;
}

static int
findkeybind(Key *list, unsigned int mod, KeySym keysym)
{
	size_t i;

	for (i = 0; i < dynarray_length(list); i++)
		if (list[i].mod == mod && list[i].keysym == keysym)
			return list[i].arg.i;
	return 0;
}

void
rlua_keybinds_set(lua_State *L, int idx)
{
	const char *at, *bad;
	unsigned int mod;
	KeySym keysym;
	Key *list;
	int i, n, dup, base, modstype, keytype, functype, desctype;

	idx = lua_absindex(L, idx);
	if (!lua_istable(L, idx))
		luaL_error(L, "radium.keybinds must be a table, got %s", luaL_typename(L, idx));
	at = rlua_where(L);
	lua_newtable(L);
	base = lua_gettop(L);
	list = dynarray_create(Key);
	n = lua_rawlen(L, idx);
	for (i = 1; i <= n; i++) {
		lua_settop(L, base);
		if (lua_rawgeti(L, idx, i) != LUA_TTABLE) {
			ui_errors_add(at, "Failed to create keybind number %d, it isn't a table", i);
			continue;
		}
		modstype = lua_rawgeti(L, base + 1, 1);
		keytype = lua_rawgeti(L, base + 1, 2);
		functype = lua_rawgeti(L, base + 1, 3);
		desctype = lua_getfield(L, base + 1, "desc");
		bad = modstype == LUA_TTABLE ? badmodifier(L, base + 2, &mod) : NULL;
		keysym = keytype == LUA_TSTRING ? xkb_keysym_from_name(lua_tostring(L, base + 3), XKB_KEYSYM_CASE_INSENSITIVE) : NoSymbol;
		if (modstype != LUA_TTABLE)
			ui_errors_add(at, "Failed to create keybind number %d, its modifiers must be a table", i);
		else if (bad)
			ui_errors_add(at, "Failed to create keybind number %d, **%s** isn't a modifier, use shift, control or mod1 to mod5", i, bad);
		else if (keytype == LUA_TNIL)
			ui_errors_add(at, "Failed to create keybind number %d, it has no key", i);
		else if (keytype != LUA_TSTRING)
			ui_errors_add(at, "Failed to create keybind number %d, its key must be a string", i);
		else if (keysym == NoSymbol)
			ui_errors_add(at, "Failed to create keybind number %d, **%s** isn't a key", i, lua_tostring(L, base + 3));
		else if (functype != LUA_TFUNCTION)
			ui_errors_add(at, "Failed to create keybind number %d, it has no function", i);
		else if (desctype != LUA_TNIL && desctype != LUA_TSTRING)
			ui_errors_add(at, "Failed to create keybind number %d, its **desc** must be a string", i);
		else if ((dup = findkeybind(list, mod, keysym)))
			ui_errors_add(at, "Failed to create keybind number %d, keybind number %d already uses the same keys", i, dup);
		else {
			Key key = { mod, keysym, rlua_keybind, { .i = i } };

			dynarray_push(list, key);
			lua_pushvalue(L, base + 4);
			lua_rawseti(L, base, i);
		}
	}
	lua_settop(L, base);
	if (!dynarray_length(list))
		ui_errors_add(at, "No keybinds were created, so radium uses its default ones");
	lua_setfield(L, LUA_REGISTRYINDEX, KEYBINDS);
	lua_pop(L, 1);
	setkeybinds(list);
}
