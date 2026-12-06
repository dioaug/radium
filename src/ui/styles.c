#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "styles.h"
#include "../util.h"
#include "../../lib/dynarray/dynarray.h"

#define CENTERED { .layout = { .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } } }
#define FIXED(n) { .size = { .minMax = { n, n } }, .type = CLAY__SIZING_TYPE_FIXED }

static const struct {
	int element;
	const char *name;
	const char *item;
	Style style;
} defaults[] = {
	{ ElementBar, NULL, NULL, { .layout = { .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } } },
	{ ElementGroup, NULL, NULL, { .layout = { .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } } },
	{ ElementModule, "tags", NULL, CENTERED },
	{ ElementItem, "tags", "tag", CENTERED },
	{ ElementModule, "custom", NULL, CENTERED },
	{ ElementModule, "time", NULL, CENTERED },
	{ ElementModule, "wintitle", NULL, CENTERED },
	{ ElementModule, "errors", NULL, CENTERED },
	{ ElementModule, "systray", NULL, CENTERED },
	{ ElementItem, "systray", "icon", CENTERED },
	{ ElementWidget, NULL, NULL, { .layout = { .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } } },
};

static const char *sides[] = { "left", "center", "right" };

static StyleRule *theme;
static size_t ntheme;
static char **strings;

static bool
same(const char *rule, const char *target)
{
	return !rule || (target && !strcmp(rule, target));
}

static void
applystate(StateStyle *s, const StateStyle *p)
{
	if (p->set & SetBackgroundColor)
		s->backgroundColor = p->backgroundColor;
	if (p->set & SetCornerRadius)
		s->cornerRadius = p->cornerRadius;
	if (p->set & SetBorderColor)
		s->border.color = p->border.color;
	if (p->set & SetBorderWidth)
		s->border.width = p->border.width;
	if (p->set & SetTextColor)
		s->textColor = p->textColor;
	if (p->set & SetPadding)
		s->padding = p->padding;
	if (p->set & SetOpacity)
		s->opacity = p->opacity;
	if (p->set & SetShadow)
		s->shadow = p->shadow;
	if (p->set & SetOutlineColor)
		s->outline.color = p->outline.color;
	if (p->set & SetOutlineWidth)
		s->outline.width = p->outline.width;
	s->set |= p->set;
}

static void
apply(Style *s, StyleProps *sizes, const StyleProps *p)
{
	if (p->set & SetWidth)
		sizes->width = p->width;
	if (p->set & SetMinWidth)
		sizes->minwidth = p->minwidth;
	if (p->set & SetMaxWidth)
		sizes->maxwidth = p->maxwidth;
	if (p->set & SetHeight)
		sizes->height = p->height;
	if (p->set & SetMinHeight)
		sizes->minheight = p->minheight;
	if (p->set & SetMaxHeight)
		sizes->maxheight = p->maxheight;
	if (p->set & SetFont)
		s->font = p->font;
	if (p->set & SetFontSize)
		s->fontsize = p->fontsize;
	if (p->set & SetFontWeight)
		s->fontweight = p->fontweight;
	if (p->set & SetFontStyle)
		s->fontstyle = p->fontstyle;
	if (p->set & SetTextVerticalAlign)
		s->textverticalalign = p->textverticalalign;
	if (p->set & SetGap)
		s->layout.childGap = p->gap;
	if (p->set & SetAlignItems)
		s->layout.childAlignment.y = p->alignitems;
	if (p->set & SetJustifyContent)
		s->layout.childAlignment.x = p->justifycontent;
	applystate(&s->base, &p->base);
	applystate(&s->subdued, &p->subdued);
	applystate(&s->selected, &p->selected);
	applystate(&s->hover, &p->hover);
}

static Clay_SizingAxis
sizingaxis(Clay_SizingAxis a, float size, float min, float max)
{
	if (!size && a.type == CLAY__SIZING_TYPE_FIXED)
		size = a.size.minMax.min;
	if (max)
		max = MAX(max, min);
	if (size)
		return (Clay_SizingAxis)FIXED(MAX(max ? MIN(size, max) : size, min));
	if (min || max)
		return (Clay_SizingAxis){ .size = { .minMax = { min, max } }, .type = CLAY__SIZING_TYPE_FIT };
	return a;
}

static int
hexdigit(char c)
{
	return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
}

static const char *
itemname(const char *module, const char *item)
{
	for (size_t i = 0; i < LENGTH(defaults); i++)
		if (defaults[i].element == ElementItem && same(module, defaults[i].name) && !strcmp(defaults[i].item, item))
			return defaults[i].item;
	return NULL;
}

static bool
matches(const StyleSelector *s, const StyleSelector *target)
{
	return s->element == target->element && same(s->side, target->side) && same(s->name, target->name)
		&& same(s->id, target->id) && same(s->item, target->item);
}

static const char *
modulename(const char *name)
{
	for (size_t i = 0; i < LENGTH(defaults); i++)
		if (defaults[i].element == ElementModule && !strcmp(defaults[i].name, name))
			return defaults[i].name;
	return NULL;
}

void
ui_styles_cleanup(void)
{
	ui_styles_settheme(NULL, 0);
	if (!strings)
		return;
	for (size_t i = 0; i < dynarray_length(strings); i++)
		free(strings[i]);
	dynarray_destroy(strings);
	strings = NULL;
}

bool
ui_styles_color(const char *s, Clay_Color *c)
{
	float v[4] = { 0, 0, 0, 255 };
	size_t len, digits, i;

	if (s[0] != '#')
		return false;
	len = strlen(++s);
	if ((len != 3 && len != 4 && len != 6 && len != 8) || strspn(s, "0123456789abcdefABCDEF") != len)
		return false;
	digits = len > 4 ? 2 : 1;
	for (i = 0; i < len / digits; i++)
		v[i] = digits == 2 ? hexdigit(s[2 * i]) * 16 + hexdigit(s[2 * i + 1]) : hexdigit(s[i]) * 17;
	*c = (Clay_Color){ v[0] / 255, v[1] / 255, v[2] / 255, v[3] / 255 };
	return true;
}

Style
ui_styles_get(StyleSelector target, const StyleProps *override)
{
	Style s = {0};
	StyleProps sizes = {0};
	const StyleSelector *r;
	size_t i;
	int specificity;

	for (i = 0; i < LENGTH(defaults); i++)
		if (defaults[i].element == target.element && same(defaults[i].name, target.name) && same(defaults[i].item, target.item)) {
			s = defaults[i].style;
			break;
		}
	for (specificity = 0; specificity <= 3; specificity++)
		for (i = 0; i < ntheme; i++) {
			r = &theme[i].selector;
			if ((r->side != NULL) + (r->name != NULL) + (r->id != NULL) == specificity && matches(r, &target))
				apply(&s, &sizes, &theme[i].props);
		}
	if (override)
		apply(&s, &sizes, override);
	s.width = sizes.width;
	s.height = sizes.height;
	s.layout.sizing.width = sizingaxis(s.layout.sizing.width, sizes.width, sizes.minwidth, sizes.maxwidth);
	s.layout.sizing.height = sizingaxis(s.layout.sizing.height, sizes.height, sizes.minheight, sizes.maxheight);
	return s;
}

const char *
ui_styles_intern(const char *s)
{
	char *copy;

	if (!strings)
		strings = dynarray_create(char *);
	for (size_t i = 0; i < dynarray_length(strings); i++)
		if (!strcmp(strings[i], s))
			return strings[i];
	copy = estrdup(s);
	dynarray_push(strings, copy);
	return copy;
}

unsigned long
ui_styles_pixel(Clay_Color c)
{
	return (unsigned long)lroundf(c.a * 255) << 24 | lroundf(c.r * c.a * 255) << 16
		| lroundf(c.g * c.a * 255) << 8 | lroundf(c.b * c.a * 255);
}

bool
ui_styles_selector(const char *s, StyleSelector *selector)
{
	char buf[256], *words[4], *p, *type = NULL, *id = NULL;
	StyleSelector sel = { .element = ElementBar };
	size_t n = 0, i;

	if (strlen(s) >= sizeof buf)
		return false;
	strcpy(buf, s);
	for (p = buf + strspn(buf, " \t\n"); *p; p += strspn(p, " \t\n")) {
		if (n == LENGTH(words))
			return false;
		words[n++] = p;
		p += strcspn(p, " \t\n");
		if (*p)
			*p++ = '\0';
	}
	if (n == 1 && !strcmp(words[0], "window")) {
		*selector = (StyleSelector){ .element = ElementWindow };
		return true;
	}
	if (n == 0 || strcmp(words[0], "bar"))
		return false;
	if (n >= 2) {
		p = words[1];
		if (strncmp(p, "modules", 7) || (p[7] && p[7] != '.'))
			return false;
		if (p[7]) {
			for (i = 0; i < LENGTH(sides) && strcmp(p + 8, sides[i]); i++);
			if (i == LENGTH(sides))
				return false;
			sel.side = sides[i];
		}
		sel.element = ElementGroup;
	}
	if (n >= 3) {
		p = words[2];
		if (strncmp(p, "module", 6))
			return false;
		p += 6;
		if (*p == '.') {
			type = ++p;
			p += strcspn(p, "#");
		}
		if (*p == '#') {
			*p++ = '\0';
			id = p;
		} else if (*p)
			return false;
		if ((type && !(sel.name = modulename(type))) || (id && (!*id || id[strcspn(id, ".#")])))
			return false;
		sel.element = ElementModule;
	}
	if (n == 4) {
		if (!(sel.item = itemname(sel.name, words[3])))
			return false;
		sel.element = ElementItem;
	}
	sel.id = id ? ui_styles_intern(id) : NULL;
	*selector = sel;
	return true;
}

void
ui_styles_settheme(const StyleRule *rules, size_t n)
{
	free(theme);
	theme = n ? ecalloc(n, sizeof(*theme)) : NULL;
	if (n)
		memcpy(theme, rules, n * sizeof(*theme));
	ntheme = n;
}
