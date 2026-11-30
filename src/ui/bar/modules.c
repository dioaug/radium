#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include "modules.h"
#include "systray.h"
#include "../../util.h"
#include "../../draw.h"
#include "../errors.h"
#include "../../../lib/dynarray/dynarray.h"
#include "../../../lib/clay/clay.h"

static const Clay_TextElementConfig ui_bar_modules_text = {
	.textColor = {1.0, 1.0, 1.0, 1.0},
	.fontId = 0,
	.wrapMode = CLAY_TEXT_WRAP_NONE,
};
static const float ui_bar_modules_boxradius = 6;
static const Clay_Color ui_bar_modules_boxbg = {0.1, 0.1, 0.1, 0.4};
static const Clay_Color ui_bar_modules_boxbd = {0.2, 0.2, 0.2, 1.0};

typedef struct {
	bool hidevacant;
} TagsConfig;

/* makes the open element take clicks for mod, if mod handles any, with
 * child as the clicked child's index (-1 for the module's own box) */
static void
ui_bar_modules_clickable(Module *mod, int child)
{
	if (mod->clickfunc)
		clay_clickable(mod, child);
}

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

static void
ui_bar_modules_layoutsystray(struct Module *mod, Monitor *m, bool updatecontent)
{
	Style tray = mod->children.style;
	unsigned int width = getsystraywidth();

	/* getsystraywidth() returns 1 when the tray has no icons */
	if (width <= 1)
		return;

	tray.layout.sizing.width = CLAY_SIZING_FIXED(width);
	CLAY_AUTO_ID(clay_style(&mod->style, 0)) {
		/* ui_bar_draw() reads this element's position into systraypos */
		CLAY(CLAY_ID("systray"), clay_style(&tray, 0)) {}
	}
}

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
ui_bar_modules_clicktags(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	if (child >= 0)
		runbuttons(ClkTagBar, &(Arg){ .ui = 1 << child }, button, state);
}

static void
ui_bar_modules_clickerrors(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	if (button == Button1)
		ui_errors_toggle(m);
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

Module
ui_bar_modules_systray(unsigned int iconsize)
{
	return (Module){
		.layoutfunc = ui_bar_modules_layoutsystray,
		.monitormode = ModuleMonitorModeMain,
		.drawonce = true,
		.updateinterval = 0,
		.children = {
			.style = {
				/* the width follows the tray's icons, see ui_bar_modules_layoutsystray() */
				.layout = { .sizing = { .height = CLAY_SIZING_FIXED(iconsize) } },
			},
		},
		.style = {
			.layout = {
				.padding = {4, 4, 0, 0},
				.childGap = 4,
				.childAlignment = { .y = CLAY_ALIGN_Y_TOP },
			},
		}
	};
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
ui_bar_modules_setsystray(Module *modules[ModuleGroupLast])
{
	Module *mod;

	showsystray = 0;
	for (int g = 0; g < ModuleGroupLast; g++) {
		for (int i = 0; i < dynarray_length(modules[g]); i++) {
			mod = &modules[g][i];
			if (mod->layoutfunc != ui_bar_modules_layoutsystray)
				continue;
			showsystray = 1;
			setsystrayiconsize(mod->children.style.layout.sizing.height.size.minMax.max);
			systrayspacing = mod->style.layout.childGap;
			systraymonitormode = mod->monitormode;
			return;
		}
	}
}

void
ui_bar_modules_fallback(Module *modules[ModuleGroupLast])
{
	for (int i = 0; i < ModuleGroupLast; i++)
		modules[i] = dynarray_create(Module);

	Module module_tags = ui_bar_modules_tags(false);

	Module module_wintitle = ui_bar_modules_wintitle();

	Module module_time = (Module){
		.layoutfunc = ui_bar_modules_layouttime,
		.drawonce = true,
		.updateinterval = 1,
		.children = {
			.content = (char *)malloc(sizeof(char) * 100),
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
	snprintf(module_time.children.content, 100, "0");

	Module module_systray = ui_bar_modules_systray(16);

	dynarray_push(modules[ModuleGroupLeft], module_tags);
	dynarray_push(modules[ModuleGroupCenter], module_wintitle);
	dynarray_push(modules[ModuleGroupRight], module_systray);
	dynarray_push(modules[ModuleGroupRight], module_time);
}
