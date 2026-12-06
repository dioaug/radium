#pragma once

#include <stdbool.h>

#include "../../draw.h"
#include "../../../lib/clay/clay.h"

enum { WidgetText, WidgetDiv };

typedef struct Widget {
	int type;
	char *text;
	bool styled;
	Style style;
	struct Widget *children;
	int nchildren;
} Widget;

Widget *ui_bar_widgets_text(const char *text);
bool ui_bar_widgets_empty(const Widget *w);
void ui_bar_widgets_clear(Widget *w);
void ui_bar_widgets_free(Widget *w);
void ui_bar_widgets_layout(const Widget *w, const Style *parent, Clay_TextElementConfig text);
