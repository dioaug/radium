#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "time.h"

static void
ui_bar_modules_layouttime(struct Module *mod, Monitor *m, bool updatecontent)
{
	if (updatecontent) {
		time_t raw_time;
		struct tm * time_info;

		time(&raw_time);
		time_info = localtime(&raw_time);

		char buffer[6];
		strftime(buffer, sizeof(buffer), "%H:%M", time_info);

		snprintf(mod->children.content, 100, "%s", buffer);
	}

	CLAY_AUTO_ID(clay_style(&mod->style, 0)) {
		CLAY_AUTO_ID(clay_style(&mod->children.style, 0)) {
			CLAY_TEXT(clay_string(mod->children.content), clay_text_style(&mod->children.style, ui_bar_modules_text, 0));
		}
	}
}

Module
ui_bar_modules_time(void)
{
	char *content = (char *)malloc(sizeof(char) * 100);

	snprintf(content, 100, "0");
	return (Module){
		.layoutfunc = ui_bar_modules_layouttime,
		.drawonce = true,
		.updateinterval = 1,
		.children = {
			.content = content,
			// .elements = boxtest,
			// .num_elements = LENGTH(boxtest),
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
