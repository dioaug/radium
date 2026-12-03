#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "time.h"

static void
ui_bar_modules_layouttime(struct Module *mod, Monitor *m, bool updatecontent)
{
	Style box;

	if (updatecontent) {
		time_t raw_time;
		struct tm * time_info;

		time(&raw_time);
		time_info = localtime(&raw_time);

		char buffer[6];
		strftime(buffer, sizeof(buffer), "%H:%M", time_info);

		snprintf(mod->children.content, 100, "%s", buffer);
	}

	box = ui_bar_modules_style(mod, NULL);
	CLAY_AUTO_ID(clay_style(&box, 0)) {
		CLAY_TEXT(clay_string(mod->children.content), clay_text_style(&box, ui_bar_modules_text, 0));
	}
}

Module
ui_bar_modules_time(void)
{
	char *content = (char *)malloc(sizeof(char) * 100);

	snprintf(content, 100, "0");
	return (Module){
		.name = "time",
		.layoutfunc = ui_bar_modules_layouttime,
		.drawonce = true,
		.updateinterval = 1,
		.children = { .content = content },
	};
}
