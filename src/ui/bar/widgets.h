#pragma once

#include <stdbool.h>

#include "../../draw.h"
#include "../../../lib/clay/clay.h"

enum { WidgetText, WidgetDiv, WidgetSvg };

typedef struct {
	char *text;
	char *font;
	uint16_t size, weight, style;
	bool colored;
	Clay_Color color;
} WidgetSpan;

typedef struct Widget {
	int type;
	char *text;
	WidgetSpan *spans;
	int nspans;
	DrwSvg *svg;
	bool styled;
	Style style;
	struct Widget *children;
	int nchildren;
} Widget;

Widget *ui_bar_widgets_text(const char *text);
void ui_bar_widgets_settext(Widget *w, const char *text);
bool ui_bar_widgets_empty(const Widget *w);
void ui_bar_widgets_clear(Widget *w);
void ui_bar_widgets_free(Widget *w);
void ui_bar_widgets_layout(const Widget *w, const Style *parent, Clay_TextElementConfig text);
