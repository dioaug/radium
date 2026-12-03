#pragma once

#include <X11/Xlib.h>

#include "../../../core.h"
#include "../../../util.h"
#include "../modules.h"

enum { Manager, Xembed, XembedInfo, XLast }; /* Xembed atoms */

extern Atom xatom[XLast];
extern int showsystray;
extern Vec2 systraypos;
extern unsigned int systrayiconsize;
extern unsigned int systrayspacing;
extern int systraymonitormode;

void setupsystray(void);
void cleanupsystray(void);
void setsystrayiconsize(unsigned int size);
unsigned int getsystraywidth();
void raisesystray(Monitor *m);
Monitor *systraywintomon(Window w);
void updatesystray(int updatebar);
int systrayclientmessage(XEvent *e);
int systraydestroynotify(XEvent *e);
int systraymaprequest(XEvent *e);
int systraypropertynotify(XEvent *e);
int systrayresizerequest(XEvent *e);
int systrayunmapnotify(XEvent *e);

Module ui_bar_modules_systray(void);
void ui_bar_modules_setsystray(Module *modules[ModuleGroupLast]);
