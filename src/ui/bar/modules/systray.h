#pragma once

#include <X11/Xlib.h>

#include "../../../core.h"
#include "../../../util.h"
#include "../modules.h"

enum { Manager, Xembed, XembedInfo, XLast }; /* Xembed atoms */

extern Atom xatom[XLast];
extern int showsystray;
extern int systraymonitormode;

void setupsystray(void);
void cleanupsystray(void);
void setsystrayiconsize(unsigned int w, unsigned int h);
int placesystray(Monitor *m);
void raisesystray(Monitor *m);
Window systraywin(Monitor *m);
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
