#include <stdio.h>
#include <stdlib.h>
#include "errors.h"
#include "../../errors.h"

static void
ui_bar_modules_layouterrors(struct Module *mod, Monitor *m, bool updatecontent)
{
	int n = ui_errors_count();
	int states = ui_errors_visible() ? ClaySelected : 0;

	if (n == 0)
		return;

	snprintf(mod->children.content, 100, "%d error%s", n, n == 1 ? "" : "s");
	CLAY_AUTO_ID(clay_style(&mod->style, 0)) {
		ui_bar_modules_clickable(mod, -1);
		CLAY_AUTO_ID(clay_style(&mod->children.style, states)) {
			CLAY_TEXT(clay_string(mod->children.content), clay_text_style(&mod->children.style, ui_bar_modules_text, states));
		}
	}
}

static void
ui_bar_modules_clickerrors(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	if (button == Button1)
		ui_errors_toggle(m);
}

Module
ui_bar_modules_errors(void)
{
	return (Module){
		.layoutfunc = ui_bar_modules_layouterrors,
		.clickfunc = ui_bar_modules_clickerrors,
		.drawonce = true,
		.updateinterval = 0,
		.children = {
			.content = (char *)malloc(sizeof(char) * 100),
			.style = {
				.layout = {
					.padding = { .left = 8, .right = 8, .top = 3, .bottom = 3 },
					.childGap = 0,
					.childAlignment = { .y = CLAY_ALIGN_Y_TOP },
				},
				.base = {
					.cornerRadius = CLAY_CORNER_RADIUS(ui_bar_modules_boxradius),
					.backgroundColor = {1.0, 0.251, 0.439, 0.1},
					.textColor = {1.0, 0.251, 0.439, 1.0},
				},
				.selected = {
					.backgroundColor = {1.0, 0.251, 0.439, 1.0},
					.textColor = {0.0, 0.0, 0.0, 0.4},
				},
				.hover = {
					.backgroundColor = {1.0, 0.251, 0.439, 1.0},
					.textColor = {0.0, 0.0, 0.0, 0.4},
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
