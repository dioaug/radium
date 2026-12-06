/* See LICENSE file for copyright and license details. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <lua.h>
#include <lauxlib.h>

#include "../layouts.h"
#include "../ui/bar/bar.h"
#include "../ui/bar/modules/tags.h"
#include "../ui/bar/modules/wintitle.h"
#include "../ui/bar/modules/custom.h"
#include "../ui/bar/modules/systray.h"
#include "../ui/errors.h"
#include "../../lib/dynarray/dynarray.h"
#include "lua.h"
#include "lua_bar.h"
#include "lua_theme.h"
#include "lua_widgets.h"

#define MODULE "radium.bar.module"

static const struct {
	const char *name;
	unsigned int button;
} customhandlers[] = {
	{ "onclick", Button1 },
	{ "onclickmiddle", Button2 },
	{ "onclickright", Button3 },
	{ "onscrollup", Button4 },
	{ "onscrolldown", Button5 },
};

typedef struct {
	int content;
	int handlers[LENGTH(customhandlers)];
	char *at;
	bool reported;
	bool norefresh;
} CustomConfig;

static int
module_gc(lua_State *L)
{
	ui_bar_modules_free(lua_touserdata(L, 1));
	return 0;
}

static StyleProps
configstyle(lua_State *L, int config)
{
	StyleProps style = {0};
	int base = lua_gettop(L);

	if (!lua_istable(L, config))
		return style;
	lua_getfield(L, config, "style");
	luaL_argcheck(L, lua_isnil(L, -1) || lua_istable(L, -1), 1, "config.style must be a table");
	if (lua_istable(L, -1))
		rlua_theme_props(L, base + 1, &style, "config.style.", rlua_where(L));
	lua_settop(L, base);
	return style;
}

static const char *
configid(lua_State *L, int config)
{
	const char *id = NULL;

	if (!lua_istable(L, config))
		return NULL;
	if (lua_getfield(L, config, "id") != LUA_TNIL) {
		id = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : NULL;
		luaL_argcheck(L, id && id[0] && !id[strcspn(id, " \t\n#.")], 1, "config.id must be a non-empty string without spaces, # or .");
		id = ui_styles_intern(id);
	}
	lua_pop(L, 1);
	return id;
}

static int
modules_tags(lua_State *L)
{
	const char *at, *id;
	const Layout *mode;
	StyleProps style;
	Module *mod;
	int i, n, idtype, titletype, layouttype, modetype;

	luaL_checktype(L, 1, LUA_TTABLE);
	lua_settop(L, 1);
	luaL_argcheck(L, lua_geti(L, 1, 1) == LUA_TTABLE, 1, "the list of tags is missing");
	lua_getfield(L, 1, "config");
	luaL_argcheck(L, lua_isnil(L, 3) || lua_istable(L, 3), 1, "config must be a table");
	if (lua_istable(L, 3))
		lua_getfield(L, 3, "hidevacant");
	else
		lua_pushnil(L);
	style = configstyle(L, 3);
	at = rlua_where(L);
	if (!rlua_loading())
		ui_errors_add(at, "Cannot create tags after radium started, create them in the config");
	else {
		cleartags();
		n = luaL_len(L, 2);
		for (i = 1; i <= n; i++) {
			lua_settop(L, 5);
			if (lua_geti(L, 2, i) != LUA_TTABLE) {
				ui_errors_add(at, "Failed to create tag number %d, it isn't a table", i);
				continue;
			}
			idtype = lua_getfield(L, 6, "id");
			titletype = lua_getfield(L, 6, "title");
			layouttype = lua_getfield(L, 6, "layout");
			modetype = lua_getfield(L, 6, "mode");
			id = idtype == LUA_TSTRING ? lua_tostring(L, 7) : NULL;
			mode = modetype == LUA_TSTRING ? getmode(lua_tostring(L, 10)) : NULL;
			if (idtype == LUA_TNIL)
				ui_errors_add(at, "Failed to create tag number %d, it has no **id**", i);
			else if (!id || !id[0])
				ui_errors_add(at, "Failed to create tag number %d, its **id** must be a non-empty string", i);
			else if (titletype != LUA_TNIL && titletype != LUA_TSTRING)
				ui_errors_add(at, "Failed to create tag **%s**, its **title** must be a string", id);
			else if (layouttype != LUA_TNIL && layouttype != LUA_TSTRING)
				ui_errors_add(at, "Failed to create tag **%s**, its **layout** must be a string", id);
			else if (modetype != LUA_TNIL && modetype != LUA_TSTRING)
				ui_errors_add(at, "Failed to create tag **%s**, its **mode** must be a string", id);
			else if (tagindex(id) >= 0)
				ui_errors_add(at, "Failed to create tag **%s**, another tag has the same id", id);
			else if (!addtag(id, titletype == LUA_TSTRING ? lua_tostring(L, 8) : id, layouttype == LUA_TSTRING ? lua_tostring(L, 9) : NULL, mode))
				ui_errors_add(at, "Failed to create tag **%s**, radium can't have more than %d tags", id, MAXTAGS);
			else if (modetype == LUA_TSTRING && !mode)
				ui_errors_add(at, "Cannot use the mode **%s** on tag **%s**, no mode has that id", lua_tostring(L, 10), id);
		}
		if (!ntags)
			ui_errors_add(at, "No tags were created, so radium uses its default ones");
	}
	lua_settop(L, 4);
	mod = lua_newuserdatauv(L, sizeof(*mod), 0);
	*mod = ui_bar_modules_tags(lua_toboolean(L, 4));
	mod->style = style;
	luaL_setmetatable(L, MODULE);
	return 1;
}

static int
modules_wintitle(lua_State *L)
{
	StyleProps style = {0};
	Module *mod;

	if (!lua_isnoneornil(L, 1))
		luaL_checktype(L, 1, LUA_TTABLE);
	lua_settop(L, 1);
	if (lua_istable(L, 1) && lua_getfield(L, 1, "config") != LUA_TNIL) {
		luaL_argcheck(L, lua_istable(L, 2), 1, "config must be a table");
		style = configstyle(L, 2);
	}
	mod = lua_newuserdatauv(L, sizeof(*mod), 0);
	*mod = ui_bar_modules_wintitle();
	mod->style = style;
	luaL_setmetatable(L, MODULE);
	return 1;
}

static Widget *
custom_widget(lua_State *L, int idx, const char *at)
{
	Widget *w = NULL;

	if (lua_type(L, idx) == LUA_TSTRING || lua_type(L, idx) == LUA_TNUMBER || lua_istable(L, idx))
		w = rlua_widget(L, idx, "content", at);
	return w ? w : ui_bar_widgets_text("");
}

static Widget *
custom_call(CustomConfig *cfg)
{
	lua_State *L = rlua_state();
	unsigned int generation = ui_bar_modulesgeneration();
	int base = lua_gettop(L), n;
	Widget *w = NULL;

	lua_pushcfunction(L, rlua_msghandler);
	lua_rawgeti(L, LUA_REGISTRYINDEX, cfg->content);
	if (lua_pcall(L, 0, 1, base + 1) != LUA_OK)
		fprintf(stderr, "radium: %s\n", lua_tostring(L, -1));
	else if (generation == ui_bar_modulesgeneration()) {
		n = ui_errors_count();
		w = custom_widget(L, -1, cfg->at);
		if (cfg->reported)
			while (ui_errors_count() > n)
				ui_errors_remove(ui_errors_count() - 1);
		else
			cfg->reported = ui_errors_count() > n;
	}
	lua_settop(L, base);
	return w;
}

static Widget *
custom_update(Module *mod)
{
	return custom_call(mod->config);
}

static bool
custom_click(Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	CustomConfig *cfg = mod->config;

	for (int i = 0; i < LENGTH(customhandlers); i++)
		if (customhandlers[i].button == button && cfg->handlers[i] != LUA_NOREF) {
			rlua_callref(cfg->handlers[i]);
			return !cfg->norefresh;
		}
	return false;
}

static void
custom_free(Module *mod)
{
	CustomConfig *cfg = mod->config;

	rlua_unref(cfg->content);
	for (int i = 0; i < LENGTH(customhandlers); i++)
		rlua_unref(cfg->handlers[i]);
	free(cfg->at);
}

static int
modules_refresh(lua_State *L)
{
	ui_bar_refreshmodules(luaL_optstring(L, 1, NULL));
	return 0;
}

static int
modules_custom(lua_State *L)
{
	CustomConfig *cfg = NULL;
	StyleProps style;
	Module *mod;
	const char *id, *at;
	Widget *root = NULL;
	int contenttype, i, clicks = 0, refresh = 1;

	luaL_checktype(L, 1, LUA_TTABLE);
	lua_settop(L, 1);
	contenttype = lua_geti(L, 1, 1);
	luaL_argcheck(L, contenttype == LUA_TSTRING || contenttype == LUA_TNUMBER || contenttype == LUA_TTABLE
		|| contenttype == LUA_TFUNCTION, 1, "the content must be a string, a widget or a function");
	lua_getfield(L, 1, "config");
	luaL_argcheck(L, lua_isnil(L, 3) || lua_istable(L, 3), 1, "config must be a table");
	if (lua_istable(L, 3)) {
		lua_getfield(L, 3, "updateinterval");
		for (i = 0; i < LENGTH(customhandlers); i++)
			lua_getfield(L, 3, customhandlers[i].name);
	} else
		lua_settop(L, 4 + LENGTH(customhandlers));
	luaL_argcheck(L, lua_isnil(L, 4) || lua_type(L, 4) == LUA_TNUMBER, 1, "config.updateinterval must be a number");
	for (i = 0; i < LENGTH(customhandlers); i++) {
		if (!lua_isnil(L, 5 + i) && !lua_isfunction(L, 5 + i))
			luaL_argerror(L, 1, lua_pushfstring(L, "config.%s must be a function", customhandlers[i].name));
		clicks |= lua_isfunction(L, 5 + i);
	}
	if (lua_istable(L, 3)) {
		lua_getfield(L, 3, "refreshonevent");
		luaL_argcheck(L, lua_isnil(L, -1) || lua_isboolean(L, -1), 1, "config.refreshonevent must be a boolean");
		refresh = lua_isnil(L, -1) || lua_toboolean(L, -1);
		lua_pop(L, 1);
	}
	id = configid(L, 3);
	style = configstyle(L, 3);
	at = rlua_where(L);
	if (contenttype != LUA_TFUNCTION)
		root = custom_widget(L, 2, at);
	if (contenttype == LUA_TFUNCTION || clicks) {
		cfg = ecalloc(1, sizeof(*cfg));
		cfg->content = LUA_NOREF;
		cfg->norefresh = !refresh;
		for (i = 0; i < LENGTH(customhandlers); i++) {
			cfg->handlers[i] = LUA_NOREF;
			if (lua_isfunction(L, 5 + i)) {
				lua_pushvalue(L, 5 + i);
				cfg->handlers[i] = luaL_ref(L, LUA_REGISTRYINDEX);
			}
		}
		if (contenttype == LUA_TFUNCTION) {
			cfg->at = at ? estrdup(at) : NULL;
			lua_pushvalue(L, 2);
			cfg->content = luaL_ref(L, LUA_REGISTRYINDEX);
			if (!(root = custom_call(cfg)))
				root = ui_bar_widgets_text("");
		}
	}
	mod = lua_newuserdatauv(L, sizeof(*mod), 0);
	*mod = ui_bar_modules_custom(root, lua_tonumber(L, 4));
	mod->id = id;
	mod->style = style;
	luaL_setmetatable(L, MODULE);
	if (cfg) {
		mod->config = cfg;
		mod->freefunc = custom_free;
		if (cfg->content != LUA_NOREF)
			mod->updatefunc = custom_update;
		if (clicks)
			mod->clickfunc = custom_click;
	}
	return 1;
}

static int
modules_systray(lua_State *L)
{
	StyleProps style = {0};
	Module *mod;

	if (!lua_isnoneornil(L, 1))
		luaL_checktype(L, 1, LUA_TTABLE);
	lua_settop(L, 1);
	if (lua_istable(L, 1) && lua_getfield(L, 1, "config") != LUA_TNIL) {
		luaL_argcheck(L, lua_istable(L, 2), 1, "config must be a table");
		style = configstyle(L, 2);
	}
	mod = lua_newuserdatauv(L, sizeof(*mod), 0);
	*mod = ui_bar_modules_systray();
	mod->style = style;
	luaL_setmetatable(L, MODULE);
	return 1;
}

static int
bar_switchtag(lua_State *L)
{
	viewtag(&(Arg){ .v = luaL_checkstring(L, 1) });
	return 0;
}

static int
bar_toggletag(lua_State *L)
{
	int i = tagindex(luaL_checkstring(L, 1));

	if (selmon && i >= 0)
		toggleview(&(Arg){ .ui = 1 << i });
	return 0;
}

static int
bar_toggle(lua_State *L)
{
	if (selmon)
		togglebar(&(Arg){0});
	return 0;
}

static int
isplaced(Module *groups[], int last, ModLayoutFunc layoutfunc)
{
	size_t i;
	int g;

	for (g = 0; g <= last; g++)
		for (i = 0; i < dynarray_length(groups[g]); i++)
			if (groups[g][i].layoutfunc == layoutfunc)
				return 1;
	return 0;
}

void
rlua_bar_set(lua_State *L, int idx)
{
	static const char *names[] = {
		[ModuleGroupLeft] = "left",
		[ModuleGroupCenter] = "center",
		[ModuleGroupRight] = "right",
	};
	Module *groups[ModuleGroupLast], *mod;
	const char *at;
	int g, i, n;

	idx = lua_absindex(L, idx);
	if (!lua_istable(L, idx))
		luaL_error(L, "radium.bar must be a table, got %s", luaL_typename(L, idx));
	if (lua_getfield(L, idx, "modules") == LUA_TNIL) {
		lua_pop(L, 1);
		return;
	}
	if (!lua_istable(L, -1))
		luaL_error(L, "radium.bar.modules must be a table, got %s", luaL_typename(L, -1));
	for (g = 0; g < ModuleGroupLast; g++) {
		lua_getfield(L, -1, names[g]);
		if (!lua_isnil(L, -1) && !lua_istable(L, -1))
			luaL_error(L, "radium.bar.modules.%s must be a table, got %s", names[g], luaL_typename(L, -1));
		n = lua_istable(L, -1) ? lua_rawlen(L, -1) : 0;
		for (i = 1; i <= n; i++) {
			lua_rawgeti(L, -1, i);
			if (!luaL_testudata(L, -1, MODULE))
				luaL_error(L, "radium.bar.modules.%s[%d] must be a module, got %s", names[g], i, luaL_typename(L, -1));
			lua_pop(L, 1);
		}
		lua_pop(L, 1);
	}
	at = rlua_where(L);
	for (g = 0; g < ModuleGroupLast; g++) {
		groups[g] = dynarray_create(Module);
		lua_getfield(L, -2, names[g]);
		n = lua_istable(L, -1) ? lua_rawlen(L, -1) : 0;
		for (i = 1; i <= n; i++) {
			lua_rawgeti(L, -1, i);
			mod = lua_touserdata(L, -1);
			if (!mod->layoutfunc)
				ui_errors_add(at, "Cannot add the module at **radium.bar.modules.%s[%d]**, it was already added", names[g], i);
			else if (mod->drawonce && isplaced(groups, g, mod->layoutfunc))
				ui_errors_add(at, "Cannot add the module at **radium.bar.modules.%s[%d]**, it's a duplicate of a module that can only be drawn once", names[g], i);
			else {
				dynarray_push(groups[g], *mod);
				*mod = (Module){0};
			}
			lua_pop(L, 1);
		}
		lua_pop(L, 1);
	}
	lua_pop(L, 2);
	ui_bar_setmodules(groups);
}

int
luaopen_radium_bar(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "switchtag", bar_switchtag },
		{ "toggletag", bar_toggletag },
		{ "toggle", bar_toggle },
		{ NULL, NULL }
	};
	static const luaL_Reg modules[] = {
		{ "tags", modules_tags },
		{ "wintitle", modules_wintitle },
		{ "custom", modules_custom },
		{ "systray", modules_systray },
		{ "refresh", modules_refresh },
		{ NULL, NULL }
	};

	luaL_newmetatable(L, MODULE);
	lua_pushcfunction(L, module_gc);
	lua_setfield(L, -2, "__gc");
	lua_pop(L, 1);
	luaL_newlib(L, funcs);
	luaL_newlib(L, modules);
	lua_setfield(L, -2, "modules");
	return 1;
}
