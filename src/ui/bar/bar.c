#include <math.h>
#include <stdbool.h>
#include <time.h>
#include "bar.h"
#include "modules/errors.h"
#include "modules/systray.h"
#include "../styles.h"
#include "../../util.h"
#include "../../draw.h"
#include "../../../lib/dynarray/dynarray.h"
#include "../../../lib/clay/clay.h"

static ModuleGroup ui_bar_modulegroups[ModuleGroupLast];
static struct {
	Window win;
	void *mod;
	int child;
	unsigned int button, state;
} ui_bar_press;
static bool ui_bar_updating;
static bool ui_bar_held;
static bool ui_bar_unset = true;
static unsigned int ui_bar_generation;
static Clay_Padding ui_bar_padding;
static Clay_SizingAxis ui_bar_height;

Bar ui_bar = {
	.dimensions = {0,1},
};

static Monitor *
ui_bar_wintomon(Window w)
{
	Monitor *m;

	for (m = mons; m; m = m->next)
		if (w == m->barwin)
			return m;
	return NULL;
}

Monitor *
ui_bar_modulemon(int monitormode)
{
	switch (monitormode) {
	case ModuleMonitorModeSelected:
		return selmon;
	case ModuleMonitorModeMain:
		return mons;
	}
	return NULL;
}

static void
ui_bar_layout(Monitor *m)
{
	static const Clay_LayoutAlignmentX groupalign[] = {
		[ModuleGroupLeft] = CLAY_ALIGN_X_LEFT,
		[ModuleGroupCenter] = CLAY_ALIGN_X_CENTER,
		[ModuleGroupRight] = CLAY_ALIGN_X_RIGHT,
	};
	Style bar = ui_styles_get((StyleSelector){ .element = ElementBar }, NULL), groupstyle;
	Clay_ElementDeclaration root;

	ui_bar_height = bar.layout.sizing.height;
	bar.layout.sizing = (Clay_Sizing){
		.width = CLAY_SIZING_GROW(0),
		.height = CLAY_SIZING_FIXED(ui_bar.dimensions.height),
	};

	CLAY(CLAY_ID("bar"), root = clay_style(&bar, 0)) {
		ui_bar_padding = root.layout.padding;
		for (int g = 0; g < LENGTH(ui_bar_modulegroups); g++) {
			ModuleGroup *group = &ui_bar_modulegroups[g];

			CLAY(CLAY_IDI("column", g), {
				.layout = {
					.sizing = { .width = CLAY_SIZING_GROW(0) },
					.childAlignment = { .x = groupalign[g] },
				},
			}) {
				if (dynarray_length(group->modules) > 0) {
					groupstyle = ui_styles_get((StyleSelector){ .element = ElementGroup, .side = ui_bar_modules_groupnames[g] }, NULL);
					CLAY(CLAY_IDI("group", g), clay_style(&groupstyle, 0)) {
						for (int i = 0; i < dynarray_length(group->modules); i++) {
							Module *mod = &group->modules[i];
							Monitor *on = ui_bar_modulemon(mod->monitormode);

							if (on && on != m)
								continue;
							mod->layoutfunc(mod, m, mod->updatecontent);
							mod->updatecontent = false;
						}
					}
				}
			}
		}
	}
}

static int
ui_bar_fitheight(void)
{
	float h = 0;

	for (int g = 0; g < LENGTH(ui_bar_modulegroups); g++)
		h = MAX(h, Clay_GetElementData(CLAY_IDI("column", g)).boundingBox.height);
	h = MAX(ceilf(h + ui_bar_padding.top + ui_bar_padding.bottom), ui_bar_height.size.minMax.min);
	return ui_bar_height.size.minMax.max > 0 ? MIN(h, ui_bar_height.size.minMax.max) : h;
}

void
ui_bar_draw(Monitor *m)
{
	Clay_RenderCommandArray cmds;
	Monitor *mon;
	int height = 0, resized, moved;

	if (!m->showbar || !m->barwin || ui_bar_updating || ui_bar_held)
		return;

	ui_bar_updating = true;

	/* the bar sizes its own height; the layout height only bounds culling */
	clay_layout_begin(&m->barpointer, (Clay_Dimensions){ m->ww, m->mh });
	ui_bar_layout(m);
	cmds = clay_layout_end();

	m->barh = ui_bar_fitheight();
	for (mon = mons; mon; mon = mon->next)
		if (mon->showbar)
			height = MAX(height, mon->barh);
	if ((resized = height != ui_bar.dimensions.height)) {
		ui_bar.dimensions.height = height;
		clay_layout_begin(&m->barpointer, (Clay_Dimensions){ m->ww, m->mh });
		ui_bar_layout(m);
		cmds = clay_layout_end();
		for (mon = mons; mon; mon = mon->next)
			updatebarpos(mon);
		arrange(NULL);
	}
	resizebarwin(m);

	moved = placesystray(m);

	drw_clear(drw);
	clay_layout_render(drw, cmds);
	drw_map(drw, m->barwin, 0, 0, m->ww, ui_bar.dimensions.height);

	ui_bar_updating = false;

	if (resized)
		for (mon = mons; mon; mon = mon->next)
			if (mon != m)
				ui_bar_draw(mon);
	if (resized || moved)
		updatesystray(0);
}

void
ui_bar_drawall(void)
{
	Monitor *m;

	for (m = mons; m; m = m->next)
		ui_bar_draw(m);
}

void
ui_bar_hold(bool hold)
{
	ui_bar_held = hold;
	if (!hold)
		ui_bar_drawall();
}

static void
ui_bar_freemodules(Module *modules)
{
	for (int i = 0; i < dynarray_length(modules); i++)
		ui_bar_modules_free(&modules[i]);
	dynarray_destroy(modules);
}

void
ui_bar_setmodules(Module *modules[ModuleGroupLast])
{
	Module errors = ui_bar_modules_errors();
	Module *right = dynarray_create(Module);

	for (int i = 0; i < dynarray_length(modules[ModuleGroupRight]); i++)
		dynarray_push(right, modules[ModuleGroupRight][i]);
	dynarray_push(right, errors);
	dynarray_destroy(modules[ModuleGroupRight]);
	modules[ModuleGroupRight] = right;
	for (int g = 0; g < ModuleGroupLast; g++)
		for (int i = 0; i < dynarray_length(modules[g]); i++)
			modules[g][i].group = g;
	ui_bar_modules_setsystray(modules);
	for (int g = 0; g < LENGTH(ui_bar_modulegroups); g++) {
		if (ui_bar_modulegroups[g].modules)
			ui_bar_freemodules(ui_bar_modulegroups[g].modules);
		ui_bar_modulegroups[g].modules = modules[g];
	}
	ui_bar_generation++;
	ui_bar_press.win = None;
	ui_bar_unset = false;
	ui_bar_drawall();
	if (!ui_bar_held && mons && mons->barwin)
		updatesystray(0);
}

void
ui_bar_restyle(void)
{
	Module *modules[ModuleGroupLast];

	if (ui_bar_modulegroups[ModuleGroupLeft].modules) {
		for (int g = 0; g < ModuleGroupLast; g++)
			modules[g] = ui_bar_modulegroups[g].modules;
		ui_bar_modules_setsystray(modules);
	}
	ui_bar_drawall();
	if (!ui_bar_held && mons && mons->barwin)
		updatesystray(0);
}

void
ui_bar_unsetmodules(void)
{
	Module *modules[ModuleGroupLast];

	for (int g = 0; g < ModuleGroupLast; g++)
		modules[g] = dynarray_create(Module);
	ui_bar_setmodules(modules);
	ui_bar_unset = true;
}

void
ui_bar_setup(void)
{
	Module *modules[ModuleGroupLast];

	if (!ui_bar_unset)
		return;
	ui_bar_modules_fallback(modules);
	ui_bar_setmodules(modules);
}

void
ui_bar_cleanup(void)
{
	for (int i = 0; i < LENGTH(ui_bar_modulegroups); i++)
		ui_bar_freemodules(ui_bar_modulegroups[i].modules);
}

static double
ui_bar_now(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static bool ui_bar_runningcontent;

static bool
ui_bar_updatecontent(Module *mod, unsigned int generation)
{
	Widget *content;

	mod->updatecontent = true;
	if (!mod->updatefunc)
		return true;
	ui_bar_runningcontent = true;
	content = mod->updatefunc(mod);
	ui_bar_runningcontent = false;
	if (generation != ui_bar_generation) {
		ui_bar_widgets_free(content);
		return false;
	}
	if (content) {
		ui_bar_widgets_free(mod->children.root);
		mod->children.root = content;
	}
	return true;
}

int
ui_bar_runupdateintervals(void)
{
	double now = ui_bar_now(), next = -1;
	unsigned int generation = ui_bar_generation;
	int all = 0, onsel = 0, onmain = 0;
	Monitor *on;
	Module *mod;

	for (int g = 0; g < LENGTH(ui_bar_modulegroups); g++) {
		for (int i = 0; i < dynarray_length(ui_bar_modulegroups[g].modules); i++) {
			mod = &ui_bar_modulegroups[g].modules[i];
			if (mod->updateinterval <= 0)
				continue;
			if (mod->nextupdate <= now) {
				mod->nextupdate = now + mod->updateinterval;
				if (!ui_bar_updatecontent(mod, generation))
					return 0;
				on = ui_bar_modulemon(mod->monitormode);
				all |= !on;
				onsel |= on == selmon;
				onmain |= on == mons;
			}
			if (next < 0 || mod->nextupdate < next)
				next = mod->nextupdate;
		}
	}
	if (all)
		ui_bar_drawall();
	else {
		if (onsel)
			ui_bar_draw(selmon);
		if (onmain && mons != selmon)
			ui_bar_draw(mons);
	}
	return next < 0 ? -1 : ceil((next - now) * 1000);
}

unsigned int
ui_bar_modulesgeneration(void)
{
	return ui_bar_generation;
}

void
ui_bar_refreshmodules(const char *id)
{
	unsigned int generation = ui_bar_generation;
	int all = 0, onsel = 0, onmain = 0;
	Monitor *on;
	Module *mod;

	if (ui_bar_runningcontent || ui_bar_updating)
		return;
	for (int g = 0; g < LENGTH(ui_bar_modulegroups); g++) {
		for (int i = 0; i < dynarray_length(ui_bar_modulegroups[g].modules); i++) {
			mod = &ui_bar_modulegroups[g].modules[i];
			if (!mod->updatefunc || (id && (!mod->id || strcmp(mod->id, id))))
				continue;
			if (!ui_bar_updatecontent(mod, generation))
				return;
			on = ui_bar_modulemon(mod->monitormode);
			all |= !on;
			onsel |= on == selmon;
			onmain |= on == mons;
		}
	}
	if (all)
		ui_bar_drawall();
	else {
		if (onsel)
			ui_bar_draw(selmon);
		if (onmain && mons != selmon)
			ui_bar_draw(mons);
	}
}

int
ui_bar_buttonpress(XEvent *e)
{
	XButtonPressedEvent *ev = &e->xbutton;

	if (ev->window != selmon->barwin
	|| !clay_pointer_click(&selmon->barpointer, ev->x, ev->y, &ui_bar_press.mod, &ui_bar_press.child))
		return 0;
	ui_bar_press.win = ev->window;
	ui_bar_press.button = ev->button;
	ui_bar_press.state = ev->state;
	return 1;
}

int
ui_bar_buttonrelease(XEvent *e)
{
	XButtonReleasedEvent *ev = &e->xbutton;
	Window win = ui_bar_press.win;
	unsigned int generation = ui_bar_generation;
	Monitor *m, *on;
	void *p;
	Module *mod;
	int child;

	if (!win || ev->button != ui_bar_press.button)
		return 0;
	ui_bar_press.win = None;
	if (!(ev->window == win && (m = ui_bar_wintomon(win))
	&& clay_pointer_click(&m->barpointer, ev->x, ev->y, &p, &child)
	&& p == ui_bar_press.mod && child == ui_bar_press.child))
		return 1;
	mod = p;
	if (mod->clickfunc(mod, m, child, ui_bar_press.button, ui_bar_press.state) && generation == ui_bar_generation
	&& mod->updatefunc && ui_bar_updatecontent(mod, generation)) {
		if ((on = ui_bar_modulemon(mod->monitormode)))
			ui_bar_draw(on);
		else
			ui_bar_drawall();
	}
	return 1;
}

int
ui_bar_motionnotify(XEvent *e)
{
	XMotionEvent *ev = &e->xmotion;
	Monitor *m;

	if (!(m = ui_bar_wintomon(ev->window)))
		return 0;
	if (clay_pointer_move(&m->barpointer, ev->x, ev->y))
		ui_bar_draw(m);
	return 1;
}

static Monitor *
ui_bar_crossingmon(Window w)
{
	Monitor *m = ui_bar_wintomon(w);

	return m ? m : systraywintomon(w);
}

static bool
ui_bar_pointerover(Monitor *m)
{
	Window r, child;
	int x, y, wx, wy;
	unsigned int mask;

	if (!XQueryPointer(dpy, DefaultRootWindow(dpy), &r, &child, &x, &y, &wx, &wy, &mask) || !child)
		return false;
	return child == m->barwin || systraywintomon(child) == m;
}

int
ui_bar_enternotify(XEvent *e)
{
	XCrossingEvent *ev = &e->xcrossing;
	Monitor *m;

	if (!(m = ui_bar_crossingmon(ev->window)))
		return 0;
	if (clay_pointer_move(&m->barpointer, ev->x_root - m->wx, ev->y_root - m->by))
		ui_bar_draw(m);
	return 1;
}

int
ui_bar_leavenotify(XEvent *e)
{
	XCrossingEvent *ev = &e->xcrossing;
	Monitor *m;

	if (!(m = ui_bar_crossingmon(ev->window)))
		return 0;
	if (ev->detail != NotifyInferior && !ui_bar_pointerover(m) && clay_pointer_leave(&m->barpointer))
		ui_bar_draw(m);
	return 1;
}

int
ui_bar_expose(XEvent *e)
{
	XExposeEvent *ev = &e->xexpose;
	Monitor *m;

	if (!(m = ui_bar_wintomon(ev->window)))
		return 0;
	if (ev->count == 0) {
		ui_bar_draw(m);
		if (m == selmon)
			updatesystray(0);
	}
	return 1;
}
