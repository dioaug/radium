#include "wintitle.h"

static void
ui_bar_modules_layoutwintitle(struct Module *mod, Monitor *m, bool updatecontent)
{
	if (m->sel == NULL || m->sel->name[0] == '\0')
		return;

	CLAY_AUTO_ID(clay_style(&mod->style, 0)) {
		CLAY_AUTO_ID(clay_style(&mod->children.style, 0)) {
			CLAY_TEXT(clay_string(m->sel->name), clay_text_style(&mod->children.style, ui_bar_modules_text, 0));
		}
	}
}

Module
ui_bar_modules_wintitle(void)
{
	return (Module){
		.layoutfunc = ui_bar_modules_layoutwintitle,
		.drawonce = true,
		.updateinterval = 0,
		.children = {
			.style = {
				.layout = {
					.padding = { .left = 8, .right = 8, .top = 3, .bottom = 3 },
					.childGap = 0,
					.childAlignment = { .y = CLAY_ALIGN_Y_TOP },
				},
				.base = {
					.backgroundColor = ui_bar_modules_boxbg,
					.cornerRadius = CLAY_CORNER_RADIUS(ui_bar_modules_boxradius),
					.border = { .color = ui_bar_modules_boxbd, .width = CLAY_BORDER_OUTSIDE(2) },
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
