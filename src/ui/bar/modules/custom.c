#include <string.h>
#include "custom.h"
#include "../../../util.h"

static void
ui_bar_modules_layoutcustom(struct Module *mod, Monitor *m, bool updatecontent)
{
	Style box;

	if (mod->children.content[0] == '\0')
		return;

	box = ui_bar_modules_style(mod, NULL);
	CLAY_AUTO_ID(clay_style(&box, 0)) {
		ui_bar_modules_clickable(mod, -1);
		CLAY_TEXT(clay_string(mod->children.content), clay_text_style(&box, ui_bar_modules_text, 0));
	}
}

Module
ui_bar_modules_custom(const char *text, double updateinterval)
{
	char *content = ecalloc(strlen(text) + 1, 1);

	strcpy(content, text);
	return (Module){
		.name = "custom",
		.layoutfunc = ui_bar_modules_layoutcustom,
		.drawonce = false,
		.updateinterval = updateinterval,
		.children = { .content = content },
	};
}
