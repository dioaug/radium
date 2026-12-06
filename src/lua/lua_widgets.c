#include <stdio.h>
#include <string.h>
#include <lauxlib.h>

#include "../ui/errors.h"
#include "../util.h"
#include "lua.h"
#include "lua_theme.h"
#include "lua_widgets.h"

#define MAXDEPTH 32

static bool
empty(lua_State *L, int idx)
{
	idx = lua_absindex(L, idx);
	if (!lua_istable(L, idx))
		return false;
	lua_pushnil(L);
	if (!lua_next(L, idx))
		return true;
	lua_pop(L, 2);
	return false;
}

static bool
parse(lua_State *L, int idx, Widget *w, const char *path, const char *at, int depth)
{
	StyleProps props = {0};
	char sub[256], err[256];
	const char *type, *source;
	int base = lua_gettop(L), n, i;

	idx = lua_absindex(L, idx);
	*w = (Widget){ .type = WidgetText };
	if (lua_type(L, idx) == LUA_TSTRING || lua_type(L, idx) == LUA_TNUMBER) {
		ui_bar_widgets_settext(w, lua_tostring(L, idx));
		return true;
	}
	if (!lua_istable(L, idx)) {
		ui_errors_add(at, "**%s** must be a widget or a string", path);
		return false;
	}
	if (depth > MAXDEPTH) {
		ui_errors_add(at, "**%s** is nested more than %d widgets deep", path, MAXDEPTH);
		return false;
	}
	lua_getfield(L, idx, "type");
	type = lua_tostring(L, -1);
	if (lua_type(L, -1) != LUA_TSTRING || (strcmp(type, "text") && strcmp(type, "div") && strcmp(type, "svg"))) {
		ui_errors_add(at, "**%s.type** must be \"text\", \"div\" or \"svg\"", path);
		lua_settop(L, base);
		return false;
	}
	w->type = !strcmp(type, "text") ? WidgetText : !strcmp(type, "svg") ? WidgetSvg : WidgetDiv;
	if (lua_getfield(L, idx, "style") != LUA_TNIL) {
		if (!lua_istable(L, -1))
			ui_errors_add(at, "**%s.style** must be a table", path);
		else {
			snprintf(sub, sizeof sub, "%s.style.", path);
			rlua_theme_props(L, -1, &props, sub, at);
			if ((props.base.set | props.hover.set | props.selected.set | props.subdued.set) & (SetOpacity | SetShadow))
				ui_errors_add(at, "**%s.style** can't have **opacity** or **shadow**, only windows can", path);
			w->style = ui_styles_get((StyleSelector){ .element = ElementWidget }, &props);
			w->styled = true;
		}
	}
	if (!w->styled)
		w->style = ui_styles_get((StyleSelector){ .element = ElementWidget }, NULL);
	if (w->type == WidgetText) {
		if (lua_getfield(L, idx, "text") != LUA_TSTRING && lua_type(L, -1) != LUA_TNUMBER) {
			ui_errors_add(at, "**%s.text** must be a string", path);
			lua_settop(L, base);
			return false;
		}
		ui_bar_widgets_settext(w, lua_tostring(L, -1));
	} else if (w->type == WidgetSvg) {
		if (lua_getfield(L, idx, "source") != LUA_TSTRING) {
			ui_errors_add(at, "**%s.source** must be a string", path);
			lua_settop(L, base);
			return false;
		}
		source = lua_tostring(L, -1);
		if (source[strspn(source, " \t\r\n")] != '<' && source[0] != '/' && strncmp(source, "~/", 2)) {
			lua_getfield(L, LUA_REGISTRYINDEX, CONFIGDIR);
			lua_pushvalue(L, -2);
			lua_concat(L, 2);
			source = lua_tostring(L, -1);
		}
		if (!(w->svg = drw_svg_load(source, err, sizeof err))) {
			ui_errors_add(at, "**%s.source**: %s", path, err);
			lua_settop(L, base);
			return false;
		}
	} else if (lua_getfield(L, idx, "children") != LUA_TNIL) {
		if (!lua_istable(L, -1)) {
			ui_errors_add(at, "**%s.children** must be a list of widgets", path);
			lua_settop(L, base);
			return false;
		}
		n = lua_rawlen(L, -1);
		w->children = ecalloc(n ? n : 1, sizeof(*w->children));
		for (i = 1; i <= n; i++) {
			lua_rawgeti(L, -1, i);
			snprintf(sub, sizeof sub, "%s.children[%d]", path, i);
			if (!empty(L, -1) && parse(L, -1, &w->children[w->nchildren], sub, at, depth + 1))
				w->nchildren++;
			lua_pop(L, 1);
		}
	}
	lua_settop(L, base);
	return true;
}

Widget *
rlua_widget(lua_State *L, int idx, const char *path, const char *at)
{
	Widget *w;

	if (empty(L, idx))
		return ui_bar_widgets_text("");
	w = ecalloc(1, sizeof(*w));
	if (!parse(L, idx, w, path, at, 0)) {
		ui_bar_widgets_free(w);
		return NULL;
	}
	return w;
}
