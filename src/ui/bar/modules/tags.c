#include <stdbool.h>
#include "tags.h"
#include "../../../util.h"

typedef struct {
	bool hidevacant;
} TagsConfig;

static void
ui_bar_modules_layouttags(struct Module *mod, Monitor *m, bool updatecontent)
{
	TagsConfig *cfg = mod->config;
	unsigned int occ = 0, sel = m->tagset[m->seltags], shown = TAGMASK;
	Client *c;

	for (c = m->clients; c; c = c->next)
		occ |= c->tags;
	if (cfg->hidevacant)
		shown &= occ | sel;
	if (!shown)
		return;

	CLAY_AUTO_ID(clay_style(&mod->style, 0)) {
		ui_bar_modules_clickable(mod, -1);
		for (int i = 0; i < ntags; i++) {
			int states = 0;

			if (!(shown & 1 << i))
				continue;
			if (!(occ & 1 << i))
				states |= ClaySubdued;
			if (sel & 1 << i)
				states |= ClaySelected;

			CLAY(CLAY_IDI_LOCAL("tag", i), clay_style(&mod->children.style, states)) {
				ui_bar_modules_clickable(mod, i);
				CLAY_TEXT(clay_string(tags[i].title), clay_text_style(&mod->children.style, ui_bar_modules_text, states));
			}
		}
	}
}

static void
ui_bar_modules_clicktags(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	if (child >= 0)
		runbuttons(ClkTagBar, &(Arg){ .ui = 1 << child }, button, state);
}

Module
ui_bar_modules_tags(bool hidevacant)
{
	TagsConfig *cfg = ecalloc(1, sizeof(*cfg));

	cfg->hidevacant = hidevacant;

	return (Module){
		.layoutfunc = ui_bar_modules_layouttags,
		.clickfunc = ui_bar_modules_clicktags,
		.config = cfg,
		.drawonce = true,
		.updateinterval = 0,
		.children = {
			// .elements = boxtest,
			// .num_elements = LENGTH(boxtest),
			.style = {
				.layout = {
					/* 6px and 1px of space inside the 2px border */
					.padding = { .left = 8, .right = 8, .top = 3, .bottom = 3 },
					.childGap = 0,
					.childAlignment = { .y = CLAY_ALIGN_Y_TOP },
				},
				.base = {
					.textColor = {1.0, 1.0, 1.0, 1.0},
					.cornerRadius = CLAY_CORNER_RADIUS(ui_bar_modules_boxradius),
				},
				.subdued = {
					.backgroundColor = {0.1, 0.1, 0.1, 0.0},
					.border = { .color = {0.2, 0.2, 0.2, 0.0}, .width = CLAY_BORDER_OUTSIDE(2) },
					.textColor = {0.3686, 0.3686, 0.3686, 1.0},
				},
				.selected = {
					.backgroundColor = {0.2, 0.2, 0.2, 1.0},
					.border = { .color = {0.2, 0.2, 0.2, 0.0}, .width = CLAY_BORDER_OUTSIDE(2) },
					.textColor = {1.0, 1.0, 1.0, 1.0},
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
