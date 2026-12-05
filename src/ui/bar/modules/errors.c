#include <stdio.h>
#include <stdlib.h>
#include "errors.h"
#include "../../errors.h"

static void
ui_bar_modules_layouterrors(struct Module *mod, Monitor *m, bool updatecontent)
{
	int n = ui_errors_count();
	int states = ui_errors_visible() ? ClaySelected : 0;
	Style box;

	if (n == 0)
		return;

	snprintf(mod->children.content, 100, "%d error%s", n, n == 1 ? "" : "s");
	box = ui_bar_modules_style(mod, NULL);
	CLAY_AUTO_ID(clay_style(&box, states)) {
		ui_bar_modules_clickable(mod, -1);
		CLAY_TEXT(clay_string(mod->children.content), clay_text_style(&box, ui_bar_modules_text, states));
	}
}

static bool
ui_bar_modules_clickerrors(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	if (button != Button1)
		return false;
	ui_errors_toggle(m);
	return true;
}

Module
ui_bar_modules_errors(void)
{
	return (Module){
		.name = "errors",
		.layoutfunc = ui_bar_modules_layouterrors,
		.clickfunc = ui_bar_modules_clickerrors,
		.drawonce = true,
		.updateinterval = 0,
		.children = { .content = (char *)malloc(sizeof(char) * 100) },
	};
}
