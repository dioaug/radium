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
	Style box = ui_bar_modules_style(mod, NULL), tag = ui_bar_modules_style(mod, "tag");
	unsigned int occ = 0, sel = m->tagset[m->seltags], shown = TAGMASK;
	Client *c;

	for (c = m->clients; c; c = c->next)
		occ |= c->tags;
	if (cfg->hidevacant)
		shown &= occ | sel;
	if (!shown)
		return;

	CLAY_AUTO_ID(clay_style(&box, 0)) {
		ui_bar_modules_clickable(mod, -1);
		for (int i = 0; i < ntags; i++) {
			int states = 0;

			if (!(shown & 1 << i))
				continue;
			if (!(occ & 1 << i))
				states |= ClaySubdued;
			if (sel & 1 << i)
				states |= ClaySelected;

			CLAY(CLAY_IDI_LOCAL("tag", i), clay_style(&tag, states)) {
				ui_bar_modules_clickable(mod, i);
				CLAY_TEXT(clay_string(tags[i].title), clay_text_style(&tag, ui_bar_modules_text, states));
			}
		}
	}
}

static bool
ui_bar_modules_clicktags(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	return child >= 0 && runbuttons(ClkTagBar, &(Arg){ .ui = 1 << child }, button, state);
}

Module
ui_bar_modules_tags(bool hidevacant)
{
	TagsConfig *cfg = ecalloc(1, sizeof(*cfg));

	cfg->hidevacant = hidevacant;

	return (Module){
		.name = "tags",
		.layoutfunc = ui_bar_modules_layouttags,
		.clickfunc = ui_bar_modules_clicktags,
		.config = cfg,
		.drawonce = true,
		.updateinterval = 0,
	};
}
