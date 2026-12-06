/* See LICENSE file for copyright and license details. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <lua.h>
#include <lauxlib.h>

#include "../core.h"
#include "../ui/bar/bar.h"
#include "../ui/errors.h"
#include "../ui/styles.h"
#include "../util.h"
#include "lua.h"
#include "lua_theme.h"

#define STYLE "radium.theme.style"
#define COMPOSITED (SetOpacity | SetShadow | SetOutlineColor | SetOutlineWidth)

static const char *states[] = { "hover", "selected", "subdued" };
static const char *stylewide[] = { "font", "fontsize", "fontweight", "fontstyle", "textverticalalign", "alignitems", "justifycontent", "gap",
	"width", "minwidth", "maxwidth", "height", "minheight", "maxheight", "size" };
static const char *weights[] = { "thin", "extralight", "light", "regular", "medium", "semibold", "bold", "extrabold", "black" };
static const char *fontstyles[] = { "normal", "oblique", "italic" };
static const char *verticalaligns[] = { "baseline", "top", "middle", "bottom" };
static const char *alignitems[] = { "top", "middle", "bottom" };
static const Clay_LayoutAlignmentY alignitemsy[] = { CLAY_ALIGN_Y_TOP, CLAY_ALIGN_Y_CENTER, CLAY_ALIGN_Y_BOTTOM };
static const char *justifycontent[] = { "left", "center", "right" };
static const Clay_LayoutAlignmentX justifycontentx[] = { CLAY_ALIGN_X_LEFT, CLAY_ALIGN_X_CENTER, CLAY_ALIGN_X_RIGHT };

static int
nameindex(lua_State *L, int idx, const char *names[], size_t n)
{
	size_t i;

	if (lua_type(L, idx) != LUA_TSTRING)
		return -1;
	for (i = 0; i < n; i++)
		if (!strcmp(lua_tostring(L, idx), names[i]))
			return i;
	return -1;
}

static int
number(lua_State *L, int idx, int integer, lua_Number min, lua_Number *v)
{
	if (lua_type(L, idx) != LUA_TNUMBER)
		return 0;
	*v = lua_tonumber(L, idx);
	return *v >= min && *v <= 65535 && (!integer || *v == floor(*v));
}

static int
sides(lua_State *L, int idx, int integer, lua_Number v[4])
{
	lua_Number n[4] = {0};
	int count, i, ok = 1;

	if (lua_type(L, idx) == LUA_TNUMBER) {
		if (!number(L, idx, integer, 0, &v[0]))
			return 0;
		v[1] = v[2] = v[3] = v[0];
		return 1;
	}
	if (!lua_istable(L, idx) || (count = lua_rawlen(L, idx)) < 1 || count > 4)
		return 0;
	for (i = 0; ok && i < count; i++) {
		lua_rawgeti(L, idx, i + 1);
		ok = number(L, -1, integer, 0, &n[i]);
		lua_pop(L, 1);
	}
	v[0] = n[0];
	v[1] = count > 1 ? n[1] : n[0];
	v[2] = count > 2 ? n[2] : n[0];
	v[3] = count > 3 ? n[3] : v[1];
	return ok;
}

static void
color(lua_State *L, const char *at, const char *name, Clay_Color *c, unsigned int *set, unsigned int bit)
{
	if (lua_type(L, -1) != LUA_TSTRING || !ui_styles_color(lua_tostring(L, -1), c))
		ui_errors_add(at, "**%s** must be a color, like \"#ffffff\" or \"#000000ff\"", name);
	else
		*set |= bit;
}

static void
pixels(lua_State *L, const char *at, const char *name, int min, uint16_t *v, unsigned int *set, unsigned int bit)
{
	lua_Number n;

	if (!number(L, -1, 1, min, &n))
		ui_errors_add(at, min ? "**%s** must be a positive integer" : "**%s** must be a non-negative integer", name);
	else {
		*v = n;
		*set |= bit;
	}
}

static void
shadow(lua_State *L, const char *at, const char *name, StateStyle *st)
{
	static const char *fields[] = { "x", "y", "blur", "spread" };
	Shadow s = { .color = { 0, 0, 0, 1 } };
	float *values[] = { &s.x, &s.y, &s.blur, &s.spread };
	lua_Number v;
	int i, ok = 1;

	if (lua_isboolean(L, -1) && !lua_toboolean(L, -1)) {
		st->shadow = (Shadow){0};
		st->set |= SetShadow;
		return;
	}
	if (!lua_istable(L, -1)) {
		ui_errors_add(at, "**%s** must be a table like **{ x = 0, y = 4, blur = 16, spread = 0, color = \"#00000080\" }**, or false", name);
		return;
	}
	lua_pushnil(L);
	while (lua_next(L, -2)) {
		if (lua_type(L, -2) != LUA_TSTRING) {
			ui_errors_add(at, "Every **%s** property needs a name, like **blur = 16**", name);
			ok = 0;
		} else if ((i = nameindex(L, -2, fields, LENGTH(fields))) >= 0) {
			if (number(L, -1, 0, i == 2 ? 0 : -65535, &v))
				*values[i] = v;
			else {
				ui_errors_add(at, i == 2 ? "**%s.%s** must be a non-negative number" : "**%s.%s** must be a number",
					name, fields[i]);
				ok = 0;
			}
		} else if (!strcmp(lua_tostring(L, -2), "color")) {
			if (lua_type(L, -1) != LUA_TSTRING || !ui_styles_color(lua_tostring(L, -1), &s.color)) {
				ui_errors_add(at, "**%s.color** must be a color, like \"#000000\" or \"#00000080\"", name);
				ok = 0;
			}
		} else {
			ui_errors_add(at, "**%s.%s** isn't a shadow property, it takes x, y, blur, spread and color", name,
				lua_tostring(L, -2));
			ok = 0;
		}
		lua_pop(L, 1);
	}
	if (ok) {
		st->shadow = s;
		st->set |= SetShadow;
	}
}

static void
parse(lua_State *L, int idx, StyleProps *p, StateStyle *st, const char *path, const char *at)
{
	StateStyle *statestyles[] = { &p->hover, &p->selected, &p->subdued };
	char name[128], sub[sizeof name + 1];
	const char *key;
	lua_Number v[4];
	int i;

	idx = lua_absindex(L, idx);
	lua_pushnil(L);
	while (lua_next(L, idx)) {
		if (lua_type(L, -2) != LUA_TSTRING) {
			ui_errors_add(at, "Every style property needs a name, like **textcolor = \"#ffffff\"**");
			lua_pop(L, 1);
			continue;
		}
		key = lua_tostring(L, -2);
		snprintf(name, sizeof name, "%s%s", path, key);
		if ((i = nameindex(L, -2, states, LENGTH(states))) >= 0) {
			if (st != &p->base)
				ui_errors_add(at, "Cannot set **%s**, states can't be nested", name);
			else if (!lua_istable(L, -1))
				ui_errors_add(at, "**%s** must be a table", name);
			else {
				snprintf(sub, sizeof sub, "%s.", name);
				parse(L, -1, p, statestyles[i], sub, at);
			}
		} else if (st != &p->base && nameindex(L, -2, stylewide, LENGTH(stylewide)) >= 0)
			ui_errors_add(at, "Cannot set **%s**, it can't change with the state", name);
		else if (!strcmp(key, "font")) {
			if (lua_type(L, -1) != LUA_TSTRING || !lua_tostring(L, -1)[0])
				ui_errors_add(at, "**%s** must be a font name", name);
			else {
				p->font = ui_styles_intern(lua_tostring(L, -1));
				p->set |= SetFont;
			}
		} else if (!strcmp(key, "fontsize")) {
			if (!number(L, -1, 1, 1, &v[0]))
				ui_errors_add(at, "**%s** must be a positive integer", name);
			else {
				p->fontsize = v[0];
				p->set |= SetFontSize;
			}
		} else if (!strcmp(key, "fontweight")) {
			if ((i = nameindex(L, -1, weights, LENGTH(weights))) < 0)
				ui_errors_add(at, "**%s** must be thin, extralight, light, regular, medium, semibold, bold, extrabold or black", name);
			else {
				p->fontweight = WeightThin + i;
				p->set |= SetFontWeight;
			}
		} else if (!strcmp(key, "fontstyle")) {
			if ((i = nameindex(L, -1, fontstyles, LENGTH(fontstyles))) < 0)
				ui_errors_add(at, "**%s** must be normal, oblique or italic", name);
			else {
				p->fontstyle = StyleNormal + i;
				p->set |= SetFontStyle;
			}
		} else if (!strcmp(key, "textverticalalign")) {
			if ((i = nameindex(L, -1, verticalaligns, LENGTH(verticalaligns))) < 0)
				ui_errors_add(at, "**%s** must be baseline, top, middle or bottom", name);
			else {
				p->textverticalalign = VAlignBaseline + i;
				p->set |= SetTextVerticalAlign;
			}
		} else if (!strcmp(key, "alignitems")) {
			if ((i = nameindex(L, -1, alignitems, LENGTH(alignitems))) < 0)
				ui_errors_add(at, "**%s** must be top, middle or bottom", name);
			else {
				p->alignitems = alignitemsy[i];
				p->set |= SetAlignItems;
			}
		} else if (!strcmp(key, "justifycontent")) {
			if ((i = nameindex(L, -1, justifycontent, LENGTH(justifycontent))) < 0)
				ui_errors_add(at, "**%s** must be left, center or right", name);
			else {
				p->justifycontent = justifycontentx[i];
				p->set |= SetJustifyContent;
			}
		} else if (!strcmp(key, "gap")) {
			if (!number(L, -1, 1, 0, &v[0]))
				ui_errors_add(at, "**%s** must be a non-negative integer", name);
			else {
				p->gap = v[0];
				p->set |= SetGap;
			}
		} else if (!strcmp(key, "width"))
			pixels(L, at, name, 1, &p->width, &p->set, SetWidth);
		else if (!strcmp(key, "minwidth"))
			pixels(L, at, name, 0, &p->minwidth, &p->set, SetMinWidth);
		else if (!strcmp(key, "maxwidth"))
			pixels(L, at, name, 1, &p->maxwidth, &p->set, SetMaxWidth);
		else if (!strcmp(key, "height"))
			pixels(L, at, name, 1, &p->height, &p->set, SetHeight);
		else if (!strcmp(key, "minheight"))
			pixels(L, at, name, 0, &p->minheight, &p->set, SetMinHeight);
		else if (!strcmp(key, "maxheight"))
			pixels(L, at, name, 1, &p->maxheight, &p->set, SetMaxHeight);
		else if (!strcmp(key, "size")) {
			if (!number(L, -1, 1, 1, &v[0]))
				ui_errors_add(at, "**%s** must be a positive integer", name);
			else {
				if (!(p->set & SetWidth))
					p->width = v[0];
				if (!(p->set & SetHeight))
					p->height = v[0];
				p->set |= SetWidth | SetHeight;
			}
		} else if (!strcmp(key, "textcolor"))
			color(L, at, name, &st->textColor, &st->set, SetTextColor);
		else if (!strcmp(key, "backgroundcolor"))
			color(L, at, name, &st->backgroundColor, &st->set, SetBackgroundColor);
		else if (!strcmp(key, "bordercolor"))
			color(L, at, name, &st->border.color, &st->set, SetBorderColor);
		else if (!strcmp(key, "borderwidth")) {
			if (!sides(L, -1, 1, v))
				ui_errors_add(at, "**%s** must be a non-negative integer, or a list of 1 to 4 of them", name);
			else {
				st->border.width = (Clay_BorderWidth){ .top = v[0], .right = v[1], .bottom = v[2], .left = v[3] };
				st->set |= SetBorderWidth;
			}
		} else if (!strcmp(key, "padding")) {
			if (!sides(L, -1, 1, v))
				ui_errors_add(at, "**%s** must be a non-negative integer, or a list of 1 to 4 of them", name);
			else {
				st->padding = (Clay_Padding){ .top = v[0], .right = v[1], .bottom = v[2], .left = v[3] };
				st->set |= SetPadding;
			}
		} else if (!strcmp(key, "cornerradius")) {
			if (!sides(L, -1, 0, v))
				ui_errors_add(at, "**%s** must be a non-negative number, or a list of 1 to 4 of them", name);
			else {
				st->cornerRadius = (Clay_CornerRadius){ .topLeft = v[0], .topRight = v[1], .bottomRight = v[2], .bottomLeft = v[3] };
				st->set |= SetCornerRadius;
			}
		} else if (!strcmp(key, "opacity")) {
			if (lua_type(L, -1) != LUA_TNUMBER || lua_tonumber(L, -1) < 0 || lua_tonumber(L, -1) > 1)
				ui_errors_add(at, "**%s** must be a number from 0 to 1", name);
			else {
				st->opacity = lua_tonumber(L, -1);
				st->set |= SetOpacity;
			}
		} else if (!strcmp(key, "shadow"))
			shadow(L, at, name, st);
		else if (!strcmp(key, "outlinecolor"))
			color(L, at, name, &st->outline.color, &st->set, SetOutlineColor);
		else if (!strcmp(key, "outlinewidth")) {
			if (!number(L, -1, 0, 0, &v[0]))
				ui_errors_add(at, "**%s** must be a non-negative number", name);
			else {
				st->outline.width = v[0];
				st->set |= SetOutlineWidth;
			}
		} else
			ui_errors_add(at, "**%s** isn't a style property", name);
		lua_pop(L, 1);
	}
}

void
rlua_theme_props(lua_State *L, int idx, StyleProps *p, const char *path, const char *at)
{
	parse(L, idx, p, &p->base, path, at);
}

static void
checkwindow(StyleProps *p, const char *at)
{
	const Clay_BorderWidth *w = &p->base.border.width;
	unsigned int states = SetBorderColor | SetCornerRadius | COMPOSITED;

	if (p->set || p->base.set & ~(states | SetBorderWidth) || (p->hover.set | p->selected.set) & ~states || p->subdued.set)
		ui_errors_add(at, "Windows can only have **bordercolor**, **borderwidth**, **cornerradius**, **opacity**, **shadow**, "
			"**outlinecolor** and **outlinewidth**, and **hover** and **selected** states without **borderwidth**");
	if (w->right != w->top || w->bottom != w->top || w->left != w->top) {
		ui_errors_add(at, "**borderwidth** must be the same on every side of a window");
		p->base.set &= ~SetBorderWidth;
	}
}

static int
theme_style(lua_State *L)
{
	const char *selector = luaL_checkstring(L, 1), *at;
	StyleRule *r;

	luaL_checktype(L, 2, LUA_TTABLE);
	lua_settop(L, 2);
	at = rlua_where(L);
	r = lua_newuserdatauv(L, sizeof(*r), 0);
	*r = (StyleRule){ .selector = { .element = ElementNone } };
	if (!ui_styles_selector(selector, &r->selector))
		ui_errors_add(at, "Cannot style **%s**, nothing has that selector", selector);
	parse(L, 2, &r->props, &r->props.base, "", at);
	if (r->selector.element == ElementWindow)
		checkwindow(&r->props, at);
	else if ((r->props.base.set | r->props.hover.set | r->props.selected.set | r->props.subdued.set) & (SetOpacity | SetShadow))
		ui_errors_add(at, "Only windows can have **opacity** and **shadow**");
	luaL_setmetatable(L, STYLE);
	return 1;
}

void
rlua_theme_set(lua_State *L, int idx)
{
	StyleRule *rules;
	int i, n;

	idx = lua_absindex(L, idx);
	if (!lua_istable(L, idx))
		luaL_error(L, "radium.theme must be a table, got %s", luaL_typename(L, idx));
	lua_getfield(L, idx, "styles");
	if (!lua_isnil(L, -1) && !lua_istable(L, -1))
		luaL_error(L, "radium.theme.styles must be a table, got %s", luaL_typename(L, -1));
	n = lua_istable(L, -1) ? lua_rawlen(L, -1) : 0;
	for (i = 1; i <= n; i++) {
		lua_rawgeti(L, -1, i);
		if (!luaL_testudata(L, -1, STYLE))
			luaL_error(L, "radium.theme.styles[%d] must be a style, got %s", i, luaL_typename(L, -1));
		lua_pop(L, 1);
	}
	rules = n ? ecalloc(n, sizeof(*rules)) : NULL;
	for (i = 1; i <= n; i++) {
		lua_rawgeti(L, -1, i);
		rules[i - 1] = *(StyleRule *)lua_touserdata(L, -1);
		lua_pop(L, 1);
	}
	lua_pop(L, 1);
	ui_styles_settheme(rules, n);
	free(rules);
	ui_bar_restyle();
	if (!rlua_loading()) {
		updateborders();
		arrange(NULL);
	}
}

int
luaopen_radium_theme(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "style", theme_style },
		{ NULL, NULL }
	};

	luaL_newmetatable(L, STYLE);
	lua_pop(L, 1);
	luaL_newlib(L, funcs);
	return 1;
}
