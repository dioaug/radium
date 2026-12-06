#include "custom.h"

static void
ui_bar_modules_layoutcustom(struct Module *mod, Monitor *m, bool updatecontent)
{
	Style box;

	if (ui_bar_widgets_empty(mod->children.root))
		return;

	box = ui_bar_modules_style(mod, NULL);
	CLAY_AUTO_ID(clay_style(&box, 0)) {
		ui_bar_modules_clickable(mod, -1);
		ui_bar_widgets_layout(mod->children.root, &box, clay_text_inherit(&box, ui_bar_modules_text, 0));
	}
}

Module
ui_bar_modules_custom(Widget *root, double updateinterval)
{
	return (Module){
		.name = "custom",
		.layoutfunc = ui_bar_modules_layoutcustom,
		.drawonce = false,
		.updateinterval = updateinterval,
		.children = { .root = root },
	};
}
