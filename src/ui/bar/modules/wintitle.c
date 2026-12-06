#include "wintitle.h"
#include "../../../scratchpads.h"

static void
ui_bar_modules_layoutwintitle(struct Module *mod, Monitor *m, bool updatecontent)
{
	Client *c = m->sel;
	Style box;

	if (m->sp && scratchpads[m->sp - 1].fullscreen)
		for (c = m->stack; c && (c->sp || !ISVISIBLE(c)); c = c->snext);
	if (c == NULL || c->name[0] == '\0')
		return;

	box = ui_bar_modules_style(mod, NULL);
	CLAY_AUTO_ID(clay_style(&box, 0)) {
		CLAY_TEXT(clay_string(c->name), clay_text_style(&box, ui_bar_modules_text, 0));
	}
}

Module
ui_bar_modules_wintitle(void)
{
	return (Module){
		.name = "wintitle",
		.layoutfunc = ui_bar_modules_layoutwintitle,
		.drawonce = true,
		.updateinterval = 0,
	};
}
