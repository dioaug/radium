#include <stdlib.h>

#include "widgets.h"
#include "../../util.h"

Widget *
ui_bar_widgets_text(const char *text)
{
	Widget *w = ecalloc(1, sizeof(*w));

	w->type = WidgetText;
	w->text = estrdup(text);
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
	free(w->children);
	free(w->text);
}

void
ui_bar_widgets_free(Widget *w)
{
	if (!w)
		return;
	ui_bar_widgets_clear(w);
	free(w);
}

void
ui_bar_widgets_layout(const Widget *w, const Style *parent, Clay_TextElementConfig text)
{
	if (w->type == WidgetText && !w->styled) {
		CLAY_TEXT(clay_string(w->text), clay_text_style(parent, text, 0));
		return;
	}
	CLAY_AUTO_ID(clay_style(&w->style, 0)) {
		if (w->type == WidgetText)
			CLAY_TEXT(clay_string(w->text), clay_text_style(&w->style, text, 0));
		else {
			text = clay_text_inherit(&w->style, text, 0);
			for (int i = 0; i < w->nchildren; i++)
				ui_bar_widgets_layout(&w->children[i], &w->style, text);
		}
	}
}
