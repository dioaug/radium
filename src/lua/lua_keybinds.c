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

static int failed;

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

static Key *
findkeybind(Key *list, unsigned int mod, KeySym keysym)
{
	size_t i;

	for (i = 0; i < dynarray_length(list); i++)
		if (list[i].mod == mod && list[i].keysym == keysym)
			return &list[i];
	return NULL;
}

static const char *
keybindname(lua_State *L, const Key *key)
{
	if (key->func == rlua_keybind)
		return lua_pushfstring(L, "keybind number %d", key->arg.i);
	lua_getfield(L, LUA_REGISTRYINDEX, BOUNDKEYBINDS);
	lua_rawgeti(L, -1, key->arg.i);
	if (lua_rawgeti(L, -1, 2) != LUA_TSTRING)
		return "another keybind";
	return lua_pushfstring(L, "the keybind bound at %s", lua_tostring(L, -1));
}

static int
checkkeybind(lua_State *L, int idx, Key *list, const char *name, const char *at, unsigned int *mod, KeySym *keysym)
{
	const char *bad;
	Key *dup;
	int ok = 0, base = lua_gettop(L), modstype, keytype, functype, desctype;

	*mod = 0;
	if (!lua_istable(L, idx)) {
		ui_errors_add(at, "Failed to create %s, it isn't a table", name);
		failed++;
		return 0;
	}
	modstype = lua_rawgeti(L, idx, 1);
	keytype = lua_rawgeti(L, idx, 2);
	functype = lua_rawgeti(L, idx, 3);
	desctype = lua_getfield(L, idx, "desc");
	bad = modstype == LUA_TTABLE ? badmodifier(L, base + 1, mod) : NULL;
	*keysym = keytype == LUA_TSTRING ? xkb_keysym_from_name(lua_tostring(L, base + 2), XKB_KEYSYM_CASE_INSENSITIVE) : NoSymbol;
	if (modstype != LUA_TTABLE)
		ui_errors_add(at, "Failed to create %s, its modifiers must be a table", name);
	else if (bad)
		ui_errors_add(at, "Failed to create %s, **%s** isn't a modifier, use shift, control or mod1 to mod5", name, bad);
	else if (keytype == LUA_TNIL)
		ui_errors_add(at, "Failed to create %s, it has no key", name);
	else if (keytype != LUA_TSTRING)
		ui_errors_add(at, "Failed to create %s, its key must be a string", name);
	else if (*keysym == NoSymbol)
		ui_errors_add(at, "Failed to create %s, **%s** isn't a key", name, lua_tostring(L, base + 2));
	else if (functype != LUA_TFUNCTION)
		ui_errors_add(at, "Failed to create %s, it has no function", name);
	else if (desctype != LUA_TNIL && desctype != LUA_TSTRING)
		ui_errors_add(at, "Failed to create %s, its **desc** must be a string", name);
	else if ((dup = findkeybind(list, *mod, *keysym)))
		ui_errors_add(at, "Failed to create %s, %s already uses the same keys", name, keybindname(L, dup));
	else
		ok = 1;
	lua_settop(L, base);
	failed += !ok;
	return ok;
}

static Key *
keptkeybinds(int keeplist)
{
	Key *list = dynarray_create(Key), *cur = getkeybinds();
	size_t i;

	for (i = 0; cur && i < dynarray_length(cur); i++)
		if (cur[i].func == rlua_boundkeybind || (keeplist && cur[i].func == rlua_keybind))
			dynarray_push(list, cur[i]);
	return list;
}

static int
keybinds_bind(lua_State *L)
{
	const char *at;
	unsigned int mod;
	KeySym keysym;
	Key *list = keptkeybinds(1);
	int bound, i;

	lua_settop(L, 1);
	at = rlua_where(L);
	if (lua_getfield(L, LUA_REGISTRYINDEX, BOUNDKEYBINDS) != LUA_TTABLE) {
		lua_pop(L, 1);
		lua_newtable(L);
		lua_pushvalue(L, -1);
		lua_setfield(L, LUA_REGISTRYINDEX, BOUNDKEYBINDS);
	}
	bound = lua_gettop(L);
	if (!checkkeybind(L, 1, list, "the keybind", at, &mod, &keysym)) {
		dynarray_destroy(list);
		return 0;
	}
	i = lua_rawlen(L, bound) + 1;
	dynarray_push_rval(list, ((Key){ mod, keysym, rlua_boundkeybind, { .i = i } }));
	lua_createtable(L, 2, 0);
	lua_rawgeti(L, 1, 3);
	lua_rawseti(L, -2, 1);
	lua_pushstring(L, at);
	lua_rawseti(L, -2, 2);
	lua_rawseti(L, bound, i);
	setkeybinds(list);
	return 0;
}

static int
keybinds_unbind(lua_State *L)
{
	void (*func)(const Arg *) = NULL;
	unsigned int mod;
	KeySym keysym;
	Key *list, *cur = getkeybinds();
	size_t i;
	int idx = 0;

	luaL_checktype(L, 1, LUA_TTABLE);
	keysym = xkb_keysym_from_name(luaL_checkstring(L, 2), XKB_KEYSYM_CASE_INSENSITIVE);
	if (badmodifier(L, 1, &mod) || keysym == NoSymbol)
		return 0;
	list = dynarray_create(Key);
	for (i = 0; cur && i < dynarray_length(cur); i++) {
		if (cur[i].func != rlua_keybind && cur[i].func != rlua_boundkeybind)
			continue;
		if (cur[i].mod == mod && cur[i].keysym == keysym) {
			func = cur[i].func;
			idx = cur[i].arg.i;
		} else
			dynarray_push(list, cur[i]);
	}
	if (!func) {
		dynarray_destroy(list);
		return 0;
	}
	lua_getfield(L, LUA_REGISTRYINDEX, func == rlua_keybind ? KEYBINDS : BOUNDKEYBINDS);
	lua_pushnil(L);
	lua_rawseti(L, -2, idx);
	setkeybinds(list);
	return 0;
}

void
rlua_keybinds_check(void)
{
	Key *cur = getkeybinds();
	size_t i;

	if (!failed)
		return;
	failed = 0;
	for (i = 0; cur && i < dynarray_length(cur); i++)
		if (cur[i].func == rlua_keybind || cur[i].func == rlua_boundkeybind)
			return;
	ui_errors_add(NULL, "No keybinds were created, so radium uses its default ones");
}

void
rlua_keybinds_set(lua_State *L, int idx)
{
	const char *at, *name;
	unsigned int mod;
	KeySym keysym;
	Key *list;
	int i, n, funcs;

	idx = lua_absindex(L, idx);
	if (!lua_istable(L, idx))
		luaL_error(L, "radium.keybinds must be a table, got %s", luaL_typename(L, idx));
	at = rlua_where(L);
	lua_newtable(L);
	funcs = lua_gettop(L);
	list = keptkeybinds(0);
	n = lua_rawlen(L, idx);
	for (i = 1; i <= n; i++) {
		name = lua_pushfstring(L, "keybind number %d", i);
		lua_rawgeti(L, idx, i);
		if (checkkeybind(L, funcs + 2, list, name, at, &mod, &keysym)) {
			dynarray_push_rval(list, ((Key){ mod, keysym, rlua_keybind, { .i = i } }));
			lua_rawgeti(L, funcs + 2, 3);
			lua_rawseti(L, funcs, i);
		}
		lua_settop(L, funcs);
	}
	lua_setfield(L, LUA_REGISTRYINDEX, KEYBINDS);
	lua_pop(L, 1);
	setkeybinds(list);
}

int
luaopen_radium_keybinds(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "bind", keybinds_bind },
		{ "unbind", keybinds_unbind },
		{ NULL, NULL }
	};

	luaL_newlib(L, funcs);
	return 1;
}
