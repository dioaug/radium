#pragma once

#include <stdbool.h>
#include <X11/Xlib.h>

#include "../../core.h"
#include "../../draw.h"
#include "../../../lib/clay/clay.h"
#include "modules.h"

typedef struct {
	Dimensions dimensions;
} Bar;

extern Bar ui_bar;

void ui_bar_setmodules(Module *modules[ModuleGroupLast]);
void ui_bar_unsetmodules(void);
void ui_bar_restyle(void);
void ui_bar_setup(void);
void ui_bar_cleanup(void);
int ui_bar_runupdateintervals(void);
void ui_bar_refreshmodules(const char *id);
unsigned int ui_bar_modulesgeneration(void);
Monitor *ui_bar_modulemon(int monitormode);
void ui_bar_draw(Monitor *m);
void ui_bar_drawall(void);
void ui_bar_hold(bool hold);
int ui_bar_buttonpress(XEvent *e);
int ui_bar_buttonrelease(XEvent *e);
int ui_bar_motionnotify(XEvent *e);
int ui_bar_enternotify(XEvent *e);
int ui_bar_leavenotify(XEvent *e);
int ui_bar_expose(XEvent *e);
