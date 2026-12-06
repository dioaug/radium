#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "widgets.h"
#include "../styles.h"
#include "../../util.h"

#define MAXTAGS 16

enum { TagB, TagI, TagColor, TagSize, TagFont };

static const char *tags[] = { [TagB] = "b", [TagI] = "i", [TagColor] = "color", [TagSize] = "size", [TagFont] = "font" };

typedef struct {
	int tag;
	WidgetSpan format;
} OpenTag;

static int
tagindex(const char *name, size_t len)
{
	for (size_t i = 0; i < LENGTH(tags); i++)
		if (strlen(tags[i]) == len && !strncmp(tags[i], name, len))
			return i;
	return -1;
}

static bool
opentag(const char *s, size_t len, WidgetSpan *f, int *tag)
{
	const char *eq = memchr(s, '=', len);
	char value[128], *end;
	size_t n = eq ? (size_t)(s + len - eq - 1) : 0;
	long size;

	if ((*tag = tagindex(s, eq ? (size_t)(eq - s) : len)) < 0 || n >= sizeof value)
		return false;
	memcpy(value, eq ? eq + 1 : "", n);
	value[n] = '\0';
	switch (*tag) {
	case TagB:
	case TagI:
		if (eq)
			return false;
		if (*tag == TagB)
			f->weight = WeightBold;
		else
			f->style = StyleItalic;
		return true;
	case TagColor:
		return eq && (f->colored = ui_styles_color(value, &f->color));
	case TagSize:
		size = strtol(value, &end, 10);
		if (!eq || end == value || *end || size <= 0 || size > 1000)
			return false;
		f->size = size;
		return true;
	case TagFont:
		if (!eq || !value[0])
			return false;
		f->font = estrdup(value);
		return true;
	}
	return false;
}

static void
addspan(Widget *w, const char *text, size_t len, const WidgetSpan *f)
{
	WidgetSpan *s;

	if (!len)
		return;
	s = &w->spans[w->nspans++];
	*s = *f;
	s->text = ecalloc(len + 1, 1);
	memcpy(s->text, text, len);
	s->font = f->font ? estrdup(f->font) : NULL;
}

void
ui_bar_widgets_settext(Widget *w, const char *text)
{
	OpenTag open[MAXTAGS];
	WidgetSpan f = {0}, next;
	const char *p, *close;
	char *plain = ecalloc(strlen(text) + 1, 1);
	size_t len = 0, start = 0;
	bool formatted = false;
	int nopen = 0, tag, n = 1;

	for (p = text; *p; p++)
		n += *p == '<';
	w->spans = ecalloc(n, sizeof(*w->spans));
	for (p = text; *p; p++) {
		if (p[0] == '<' && p[1] == '<') {
			plain[len++] = *p++;
			continue;
		}
		if (*p != '<' || !(close = strchr(p + 1, '>'))) {
			plain[len++] = *p;
			continue;
		}
		if (p[1] == '/') {
			if (!nopen || open[nopen - 1].tag != tagindex(p + 2, close - p - 2)) {
				plain[len++] = *p;
				continue;
			}
			addspan(w, plain + start, len - start, &f);
			free(f.font);
			f = open[--nopen].format;
		} else {
			next = f;
			next.font = NULL;
			if (nopen == MAXTAGS || !opentag(p + 1, close - p - 1, &next, &tag)) {
				free(next.font);
				plain[len++] = *p;
				continue;
			}
			if (!next.font && f.font)
				next.font = estrdup(f.font);
			addspan(w, plain + start, len - start, &f);
			open[nopen++] = (OpenTag){ tag, f };
			f = next;
		}
		start = len;
		p = close;
		formatted = true;
	}
	addspan(w, plain + start, len - start, &f);
	free(f.font);
	while (nopen > 0)
		free(open[--nopen].format.font);
	free(w->text);
	w->text = plain;
	if (!formatted) {
		for (int i = 0; i < w->nspans; i++) {
			free(w->spans[i].text);
			free(w->spans[i].font);
		}
		free(w->spans);
		w->spans = NULL;
		w->nspans = 0;
	}
}

Widget *
ui_bar_widgets_text(const char *text)
{
	Widget *w = ecalloc(1, sizeof(*w));

	w->type = WidgetText;
	ui_bar_widgets_settext(w, text);
	return w;
}

bool
ui_bar_widgets_empty(const Widget *w)
{
	return !w || (w->type == WidgetText && !w->text[0]);
}

void
ui_bar_widgets_clear(Widget *w)
{
	for (int i = 0; i < w->nchildren; i++)
		ui_bar_widgets_clear(&w->children[i]);
	for (int i = 0; i < w->nspans; i++) {
		free(w->spans[i].text);
		free(w->spans[i].font);
	}
	free(w->spans);
	free(w->children);
	free(w->text);
	drw_svg_free(w->svg);
}

void
ui_bar_widgets_free(Widget *w)
{
	if (!w)
		return;
	ui_bar_widgets_clear(w);
	free(w);
}

static void
layouttext(const Widget *w, Clay_TextElementConfig text)
{
	static const Clay_LayoutAlignmentY align[] = {
		[VAlignTop] = CLAY_ALIGN_Y_TOP, [VAlignMiddle] = CLAY_ALIGN_Y_CENTER, [VAlignBottom] = CLAY_ALIGN_Y_BOTTOM,
	};
	Clay_TextElementConfig t[w->nspans ? w->nspans : 1];
	float baseline[w->nspans ? w->nspans : 1], height[w->nspans ? w->nspans : 1], top = 0, bottom = 0;
	uint16_t mode = clay_text_verticalalign();
	int i;

	if (!w->nspans) {
		CLAY_TEXT(clay_string(w->text), text);
		return;
	}
	for (i = 0; i < w->nspans; i++) {
		t[i] = clay_text_font(text, w->spans[i].font, w->spans[i].size, w->spans[i].weight, w->spans[i].style);
		if (w->spans[i].colored)
			t[i].textColor = w->spans[i].color;
	}
	if (mode > VAlignBaseline && mode < LENGTH(align)) {
		CLAY_AUTO_ID({ .layout = { .childAlignment = { .y = align[mode] } } }) {
			for (i = 0; i < w->nspans; i++)
				CLAY_TEXT(clay_string(w->spans[i].text), t[i]);
		}
		return;
	}
	for (i = 0; i < w->nspans; i++)
		top = MAX(top, baseline[i] = clay_text_baseline(clay_string(w->spans[i].text), t[i], &height[i]));
	for (i = 0; i < w->nspans; i++)
		bottom = MAX(bottom, roundf(top - baseline[i]) + height[i]);
	CLAY_AUTO_ID({ .layout = { .sizing = { .height = CLAY_SIZING_FIT(bottom) } } }) {
		for (i = 0; i < w->nspans; i++)
			CLAY_TEXT(clay_string(w->spans[i].text), clay_text_offset(t[i], roundf(top - baseline[i])));
	}
}

static float
fixedsize(Clay_SizingAxis a, float padding)
{
	return a.type == CLAY__SIZING_TYPE_FIXED ? MAX(a.size.minMax.min - padding, 0) : 0;
}

static void
fitsvg(float *main, float *cross, float aspect, Clay_SizingAxis a, float padding)
{
	float max = a.type == CLAY__SIZING_TYPE_FIT && a.size.minMax.max > 0 ? MAX(a.size.minMax.max - padding, 0) : 0;
	float min = a.type == CLAY__SIZING_TYPE_FIT ? MAX(a.size.minMax.min - padding, 0) : 0;

	if (max && *main > max) {
		*main = max;
		*cross = max * aspect;
	}
	if (min && *main < min) {
		*main = min;
		*cross = min * aspect;
	}
}

static void
layoutsvg(const Widget *w, const Style *s, Clay_TextElementConfig text)
{
	Clay_Dimensions size = drw_svg_size(w->svg, clay_text(text).fontSize);
	Clay_Padding p = !s ? (Clay_Padding){0} : s->base.set & SetPadding ? s->base.padding : s->layout.padding;
	float aspect = size.width / size.height;
	float width = s ? fixedsize(s->layout.sizing.width, p.left + p.right) : 0;
	float height = s ? fixedsize(s->layout.sizing.height, p.top + p.bottom) : 0;

	if (width && height)
		size = (Clay_Dimensions){ width, height };
	else if (width)
		size = (Clay_Dimensions){ width, aspect > 0 ? width / aspect : width };
	else if (height)
		size = (Clay_Dimensions){ height * aspect, height };
	else if (s) {
		fitsvg(&size.width, &size.height, aspect > 0 ? 1 / aspect : 1, s->layout.sizing.width, p.left + p.right);
		fitsvg(&size.height, &size.width, aspect, s->layout.sizing.height, p.top + p.bottom);
	}
	clay_svg(w->svg, size, text.textColor);
}

void
ui_bar_widgets_layout(const Widget *w, const Style *parent, Clay_TextElementConfig text)
{
	if (w->type == WidgetText && !w->styled) {
		layouttext(w, clay_text_style(parent, text, 0));
		return;
	}
	if (w->type == WidgetSvg && !w->styled) {
		layoutsvg(w, NULL, clay_text_inherit(parent, text, 0));
		return;
	}
	CLAY_AUTO_ID(clay_style(&w->style, 0)) {
		if (w->type == WidgetSvg)
			layoutsvg(w, &w->style, clay_text_inherit(&w->style, text, 0));
		else if (w->type == WidgetText)
			layouttext(w, clay_text_style(&w->style, text, 0));
		else {
			text = clay_text_inherit(&w->style, text, 0);
			for (int i = 0; i < w->nchildren; i++)
				ui_bar_widgets_layout(&w->children[i], &w->style, text);
		}
	}
}
