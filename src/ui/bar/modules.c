#include <stdlib.h>
#include "modules.h"
#include "modules/tags.h"
#include "modules/time.h"
#include "modules/wintitle.h"
#include "../../../lib/dynarray/dynarray.h"
#include "../../../lib/clay/clay.h"

const Clay_TextElementConfig ui_bar_modules_text = {
	.textColor = {1.0, 1.0, 1.0, 1.0},
	.fontId = 0,
	.wrapMode = CLAY_TEXT_WRAP_NONE,
};
const char *const ui_bar_modules_groupnames[ModuleGroupLast] = {
	[ModuleGroupLeft] = "left",
	[ModuleGroupCenter] = "center",
	[ModuleGroupRight] = "right",
};

/* makes the open element take clicks for mod, if mod handles any, with
 * child as the clicked child's index (-1 for the module's own box) */
void
ui_bar_modules_clickable(Module *mod, int child)
{
	if (mod->clickfunc)
		clay_clickable(mod, child);
}

void
ui_bar_modules_free(Module *mod)
{
	if (mod->freefunc)
		mod->freefunc(mod);
	free(mod->children.content);
	ui_bar_widgets_free(mod->children.root);
	free(mod->config);
}

void
ui_bar_modules_fallback(Module *modules[ModuleGroupLast])
{
	for (int i = 0; i < ModuleGroupLast; i++)
		modules[i] = dynarray_create(Module);

	Module module_tags = ui_bar_modules_tags(false);

	Module module_wintitle = ui_bar_modules_wintitle();

	Module module_time = ui_bar_modules_time();

	dynarray_push(modules[ModuleGroupLeft], module_tags);
	dynarray_push(modules[ModuleGroupCenter], module_wintitle);
	dynarray_push(modules[ModuleGroupRight], module_time);
}

Style
ui_bar_modules_style(Module *mod, const char *item)
{
	StyleSelector target = {
		.element = item ? ElementItem : ElementModule,
		.side = ui_bar_modules_groupnames[mod->group],
		.name = mod->name,
		.id = mod->id,
		.item = item,
	};

	return ui_styles_get(target, item ? NULL : &mod->style);
}
