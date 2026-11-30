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
const float ui_bar_modules_boxradius = 6;
const Clay_Color ui_bar_modules_boxbg = {0.1, 0.1, 0.1, 0.4};
const Clay_Color ui_bar_modules_boxbd = {0.2, 0.2, 0.2, 1.0};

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
	free(mod->config);
}

void
ui_bar_modules_setup(ModuleGroup *groups)
{
	for (int i = 0; i < ModuleGroupLast; i++) {
		groups[i].style = (Style){
			.layout = {
				.padding = {0, 0, 0, 0},
				.childGap = 4,
				.childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
			},
			.base = {
				.backgroundColor = ui_bar_modules_boxbg,
				.cornerRadius = CLAY_CORNER_RADIUS(ui_bar_modules_boxradius),
				.border = { .color = ui_bar_modules_boxbd, .width = CLAY_BORDER_OUTSIDE(0) },
			},
		};
	}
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
