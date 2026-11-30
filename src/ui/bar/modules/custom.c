#include <string.h>
#include "custom.h"
#include "../../../util.h"

static void
ui_bar_modules_layoutcustom(struct Module *mod, Monitor *m, bool updatecontent)
{
	if (mod->children.content[0] == '\0')
		return;

	CLAY_AUTO_ID(clay_style(&mod->style, 0)) {
		ui_bar_modules_clickable(mod, -1);
		CLAY_AUTO_ID(clay_style(&mod->children.style, 0)) {
			CLAY_TEXT(clay_string(mod->children.content), clay_text_style(&mod->children.style, ui_bar_modules_text, 0));
		}
	}
}

Module
ui_bar_modules_custom(const char *text, double updateinterval)
{
	char *content = ecalloc(strlen(text) + 1, 1);

	strcpy(content, text);
	return (Module){
		.layoutfunc = ui_bar_modules_layoutcustom,
		.drawonce = false,
		.updateinterval = updateinterval,
		.children = {
			.content = content,
			.style = {
				.layout = {
					.padding = { .left = 8, .right = 8, .top = 3, .bottom = 3 },
					.childGap = 0,
					.childAlignment = { .y = CLAY_ALIGN_Y_TOP },
				},
				.base = {
					.backgroundColor = ui_bar_modules_boxbg,
					.cornerRadius = CLAY_CORNER_RADIUS(ui_bar_modules_boxradius),
					.border = { .color = {0.2, 0.2, 0.2, 0.0}, .width = CLAY_BORDER_OUTSIDE(2) },
				},
				.hover = {
					.border = { .color = {0.2, 0.2, 0.2, 1.0}, .width = CLAY_BORDER_OUTSIDE(2) },
					.textColor = {1.0, 1.0, 1.0, 1.0},
				},
			},
		},
		.style = {
			.layout = {
				.padding = {0, 0, 0, 0},
				.childGap = 2,
				.childAlignment = { .y = CLAY_ALIGN_Y_TOP },
			},
			.base = {
				.backgroundColor = ui_bar_modules_boxbg,
				.cornerRadius = CLAY_CORNER_RADIUS(ui_bar_modules_boxradius),
				.border = { .color = ui_bar_modules_boxbd, .width = CLAY_BORDER_OUTSIDE(0) },
			},
		}
	};
}
