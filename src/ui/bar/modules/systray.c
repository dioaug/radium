#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>
#include <X11/extensions/shape.h>
#include "systray.h"
#include "../bar.h"
#include "../../../util.h"
#include "../../../../lib/dynarray/dynarray.h"

#define _NET_SYSTEM_TRAY_ORIENTATION_HORZ 0

#define SYSTEM_TRAY_REQUEST_DOCK    0
/* XEMBED messages */
#define XEMBED_EMBEDDED_NOTIFY      0
#define XEMBED_WINDOW_ACTIVATE      1
#define XEMBED_FOCUS_IN             4
#define XEMBED_MODALITY_ON         10
#define XEMBED_MAPPED              (1 << 0)
#define XEMBED_WINDOW_ACTIVATE      1
#define XEMBED_WINDOW_DEACTIVATE    2
#define VERSION_MAJOR               0
#define VERSION_MINOR               0
#define XEMBED_EMBEDDED_VERSION (VERSION_MAJOR << 16) | VERSION_MINOR

int showsystray;

typedef struct Systray   Systray;
struct Systray {
	Window win;
	Client *icons;
};

static Systray *systray = NULL;
static unsigned long systrayorientation = _NET_SYSTEM_TRAY_ORIENTATION_HORZ;
Atom xatom[XLast];
static Vec2 systraypos, systraysize;
static unsigned int systrayiconw, systrayiconh;
int systraymonitormode;

static Monitor *
systraytomon(void)
{
	Monitor *m = ui_bar_modulemon(systraymonitormode);

	return m ? m : selmon;
}

static Client *
wintosystrayicon(Window w) {
	Client *i = NULL;

	if (!systray || !w)
		return i;
	for (i = systray->icons; i && i->win != w; i = i->next) ;
	return i;
}

Monitor *
systraywintomon(Window w)
{
	return showsystray && systray && (w == systray->win || wintosystrayicon(w)) ? systraytomon() : NULL;
}

static void
removesystrayicon(Client *i)
{
	Client **ii;

	if (!systray || !i)
		return;
	for (ii = &systray->icons; *ii && *ii != i; ii = &(*ii)->next);
	if (ii)
		*ii = i->next;
	free(i);
}

static void
updatesystrayicongeom(Client *i, int w, int h)
{
	if (!i)
		return;
	i->w = systrayiconw;
	i->h = systrayiconh;
}

static void
updatesystrayiconstate(Client *i, XPropertyEvent *ev)
{
	long flags;
	int code = 0;

	if (!systray || !i || ev->atom != xatom[XembedInfo] ||
			!(flags = getatomprop(i, xatom[XembedInfo])))
		return;

	if (flags & XEMBED_MAPPED && !i->tags) {
		i->tags = 1;
		code = XEMBED_WINDOW_ACTIVATE;
		XMapRaised(dpy, i->win);
		setclientstate(i, NormalState);
	}
	else if (!(flags & XEMBED_MAPPED) && i->tags) {
		i->tags = 0;
		code = XEMBED_WINDOW_DEACTIVATE;
		XUnmapWindow(dpy, i->win);
		setclientstate(i, WithdrawnState);
	}
	else
		return;
	sendevent(i->win, xatom[Xembed], StructureNotifyMask, CurrentTime, code, 0,
			systray->win, XEMBED_EMBEDDED_VERSION);
}

void
setsystrayiconsize(unsigned int w, unsigned int h)
{
	Client *i;

	systrayiconw = w;
	systrayiconh = h;
	if (systray)
		for (i = systray->icons; i; i = i->next) {
			i->w = w;
			i->h = h;
		}
}

int
placesystray(Monitor *m)
{
	Clay_BoundingBox b;
	Clay_ElementData el;
	Client *i;
	Vec2 pos, end;
	int n, x, y, moved;

	if (!showsystray || !systray || !systray->icons
	|| !Clay_GetElementData(CLAY_IDI("systrayicon", 0)).found)
		return 0;
	pos = (Vec2){ INT_MAX, INT_MAX };
	end = (Vec2){ INT_MIN, INT_MIN };
	for (i = systray->icons, n = 0; i; i = i->next, n++) {
		if (!(el = Clay_GetElementData(CLAY_IDI("systrayicon", n))).found)
			continue;
		b = el.boundingBox;
		pos.x = MIN(pos.x, m->wx + roundf(b.x));
		pos.y = MIN(pos.y, m->by + roundf(b.y));
		end.x = MAX(end.x, m->wx + roundf(b.x) + i->w);
		end.y = MAX(end.y, m->by + roundf(b.y) + i->h);
	}
	moved = pos.x != systraypos.x || pos.y != systraypos.y
		|| end.x - pos.x != systraysize.x || end.y - pos.y != systraysize.y;
	for (i = systray->icons, n = 0; i; i = i->next, n++) {
		if (!(el = Clay_GetElementData(CLAY_IDI("systrayicon", n))).found)
			continue;
		x = m->wx + roundf(el.boundingBox.x) - pos.x;
		y = m->by + roundf(el.boundingBox.y) - pos.y;
		moved |= x != i->x || y != i->y;
		i->x = x;
		i->y = y;
	}
	systraypos = pos;
	systraysize = (Vec2){ end.x - pos.x, end.y - pos.y };
	return moved;
}

static void
shapesystray(void)
{
	static int shape = -1;
	Client *i;
	int di, n = 0;

	if (shape < 0)
		shape = XShapeQueryExtension(dpy, &di, &di);
	for (i = systray->icons; i; i = i->next)
		n++;
	if (!shape || !n)
		return;
	XRectangle r[n];
	for (i = systray->icons, n = 0; i; i = i->next, n++)
		r[n] = (XRectangle){ i->x, i->y, i->w, i->h };
	XShapeCombineRectangles(dpy, systray->win, ShapeBounding, 0, 0, r, n, ShapeSet, Unsorted);
}

void
updatesystray(int updatebar)
{
	XWindowChanges wc;
	Client *i;
	Monitor *m = systraytomon();
	int x, y;
	unsigned int w, h;
	XSetWindowAttributes wa = {
		.background_pixel = 0,
		.border_pixel = 0,
		.colormap = cmap,
		.event_mask = ButtonPressMask | ExposureMask,
		.override_redirect = True,
	};

	if (!showsystray) {
		if (systray)
			XUnmapWindow(dpy, systray->win);
		return;
	}

	if (!systray) {
		/* init systray */
		if (!(systray = (Systray *)calloc(1, sizeof(Systray))))
			die("fatal: could not malloc() %u bytes\n", sizeof(Systray));

	wa.override_redirect = True;
	wa.event_mask = ButtonPressMask|ExposureMask;
	wa.background_pixel = 0;
	wa.border_pixel = 0;
	wa.colormap = cmap;
	systray->win = XCreateWindow(dpy, DefaultRootWindow(dpy), -1, 0, 1, 1, 0, depth,
					InputOutput, visual,
					CWOverrideRedirect|CWBackPixel|CWBorderPixel|CWColormap|CWEventMask, &wa);
	XSelectInput(dpy, systray->win, SubstructureNotifyMask|EnterWindowMask|LeaveWindowMask);
	XChangeProperty(dpy, systray->win, netatom[NetSystemTrayOrientation], XA_CARDINAL, 32,
			PropModeReplace, (unsigned char *)&systrayorientation, 1);
	XChangeProperty(dpy, systray->win, netatom[NetSystemTrayVisual], XA_VISUALID, 32,
			PropModeReplace, (unsigned char *)&visual->visualid, 1);
	XChangeProperty(dpy, systray->win, netatom[NetWMWindowType], XA_ATOM, 32,
			PropModeReplace, (unsigned char *)&netatom[NetWMWindowTypeToolbar], 1);
	XMapRaised(dpy, systray->win);
	XSetSelectionOwner(dpy, netatom[NetSystemTray], systray->win, CurrentTime);
		if (XGetSelectionOwner(dpy, netatom[NetSystemTray]) == systray->win) {
			sendevent(DefaultRootWindow(dpy), xatom[Manager], StructureNotifyMask, CurrentTime, netatom[NetSystemTray], systray->win, 0, 0);
			XSync(dpy, False);
		}
		else {
			fprintf(stderr, "radium: unable to obtain system tray.\n");
			free(systray);
			systray = NULL;
			return;
		}
	}
	if (updatebar)
		ui_bar_draw(m);
	for (i = systray->icons; i; i = i->next) {
		XMapRaised(dpy, i->win);
		XMoveResizeWindow(dpy, i->win, i->x, i->y, i->w, i->h);
		if (i->mon != m)
			i->mon = m;
	}
	x = systraypos.x;
	y = systraypos.y;
	w = MAX(systraysize.x, 1);
	h = MAX(systraysize.y, 1);
	if (!systray->icons || !m->showbar)
		x = -w;
	shapesystray();
	XMoveResizeWindow(dpy, systray->win, x, y, w, h);
	wc.x = x; wc.y = y; wc.width = w; wc.height = h;
	wc.stack_mode = Above; wc.sibling = m->barwin;
	XConfigureWindow(dpy, systray->win, CWX|CWY|CWWidth|CWHeight|CWSibling|CWStackMode, &wc);
	XMapWindow(dpy, systray->win);
	XMapSubwindows(dpy, systray->win);
	XSync(dpy, False);
}

void
setupsystray(void)
{
	xatom[Manager] = XInternAtom(dpy, "MANAGER", False);
	xatom[Xembed] = XInternAtom(dpy, "_XEMBED", False);
	xatom[XembedInfo] = XInternAtom(dpy, "_XEMBED_INFO", False);
	updatesystray(0);
}

void
cleanupsystray(void)
{
	if (!systray)
		return;
	XUnmapWindow(dpy, systray->win);
	XDestroyWindow(dpy, systray->win);
	free(systray);
	systray = NULL;
}

Window
systraywin(Monitor *m)
{
	return showsystray && systray && m == systraytomon() ? systray->win : None;
}

void
raisesystray(Monitor *m)
{
	if (showsystray && systray && m == systraytomon())
		XMapRaised(dpy, systray->win);
}

int
systrayclientmessage(XEvent *e)
{
	XWindowAttributes wa;
	XClientMessageEvent *cme = &e->xclient;
	Client *c;

	if (!systray || cme->window != systray->win || cme->message_type != netatom[NetSystemTrayOP])
		return 0;
	/* add systray icons */
	if (cme->data.l[1] == SYSTEM_TRAY_REQUEST_DOCK) {
		if (!(c = (Client *)calloc(1, sizeof(Client))))
			die("fatal: could not malloc() %u bytes\n", sizeof(Client));
		if (!(c->win = cme->data.l[2])) {
			free(c);
			return 1;
		}
		c->mon = selmon;
		c->next = systray->icons;
		systray->icons = c;
		if (!XGetWindowAttributes(dpy, c->win, &wa)) {
			/* use sane defaults */
			wa.width = systrayiconw;
			wa.height = systrayiconh;
			wa.border_width = 0;
		}
		c->x = c->oldx = c->y = c->oldy = 0;
		c->w = c->oldw = wa.width;
		c->h = c->oldh = wa.height;
		c->oldbw = wa.border_width;
		c->bw = 0;
		c->isfloating = True;
		/* reuse tags field as mapped status */
		c->tags = 1;
		updatesizehints(c);
		updatesystrayicongeom(c, wa.width, wa.height);
		XAddToSaveSet(dpy, c->win);
		XSelectInput(dpy, c->win, StructureNotifyMask | PropertyChangeMask | ResizeRedirectMask | EnterWindowMask | LeaveWindowMask);
		XReparentWindow(dpy, c->win, systray->win, 0, 0);
		sendevent(c->win, netatom[Xembed], StructureNotifyMask, CurrentTime, XEMBED_EMBEDDED_NOTIFY, 0 , systray->win, XEMBED_EMBEDDED_VERSION);
		/* FIXME not sure if I have to send these events, too */
		sendevent(c->win, netatom[Xembed], StructureNotifyMask, CurrentTime, XEMBED_FOCUS_IN, 0 , systray->win, XEMBED_EMBEDDED_VERSION);
		sendevent(c->win, netatom[Xembed], StructureNotifyMask, CurrentTime, XEMBED_WINDOW_ACTIVATE, 0 , systray->win, XEMBED_EMBEDDED_VERSION);
		sendevent(c->win, netatom[Xembed], StructureNotifyMask, CurrentTime, XEMBED_MODALITY_ON, 0 , systray->win, XEMBED_EMBEDDED_VERSION);
		XSync(dpy, False);
		// resizebarwin(selmon);
		updatesystray(1);
		setclientstate(c, NormalState);
	}
	return 1;
}

int
systraydestroynotify(XEvent *e)
{
	XDestroyWindowEvent *ev = &e->xdestroywindow;
	Client *c;

	if (!(c = wintosystrayicon(ev->window)))
		return 0;
	removesystrayicon(c);
	// resizebarwin(selmon);
	updatesystray(1);
	return 1;
}

int
systraymaprequest(XEvent *e)
{
	XMapRequestEvent *ev = &e->xmaprequest;
	Client *i;

	if (!(i = wintosystrayicon(ev->window)))
		return 0;
	sendevent(i->win, netatom[Xembed], StructureNotifyMask, CurrentTime, XEMBED_WINDOW_ACTIVATE, 0, systray->win, XEMBED_EMBEDDED_VERSION);
	// resizebarwin(selmon);
	updatesystray(1);
	return 1;
}

int
systraypropertynotify(XEvent *e)
{
	XPropertyEvent *ev = &e->xproperty;
	Client *c;

	if (!(c = wintosystrayicon(ev->window)))
		return 0;
	if (ev->atom == XA_WM_NORMAL_HINTS) {
		updatesizehints(c);
		updatesystrayicongeom(c, c->w, c->h);
	}
	else
		updatesystrayiconstate(c, ev);
	// resizebarwin(selmon);
	updatesystray(1);
	return 1;
}

int
systrayresizerequest(XEvent *e)
{
	XResizeRequestEvent *ev = &e->xresizerequest;
	Client *i;

	if (!(i = wintosystrayicon(ev->window)))
		return 0;
	updatesystrayicongeom(i, ev->width, ev->height);
	// resizebarwin(selmon);
	updatesystray(1);
	return 1;
}

int
systrayunmapnotify(XEvent *e)
{
	XUnmapEvent *ev = &e->xunmap;
	Client *c;

	if (!(c = wintosystrayicon(ev->window)))
		return 0;
	/* KLUDGE! sometimes icons occasionally unmap their windows, but do
	* _not_ destroy them. We map those windows back */
	XMapRaised(dpy, c->win);
	updatesystray(1);
	return 1;
}

static void
ui_bar_modules_layoutsystray(struct Module *mod, Monitor *m, bool updatecontent)
{
	Style box, icon;
	Client *i;
	int n;

	if (!showsystray || !systray || !systray->icons)
		return;
	box = ui_bar_modules_style(mod, NULL);
	icon = ui_bar_modules_style(mod, "icon");
	icon.layout.sizing = (Clay_Sizing){ CLAY_SIZING_FIT(0), CLAY_SIZING_FIT(0) };
	CLAY_AUTO_ID(clay_style(&box, 0)) {
		for (i = systray->icons, n = 0; i; i = i->next, n++) {
			CLAY_AUTO_ID(clay_style(&icon, 0)) {
				ui_bar_modules_clickable(mod, n);
				CLAY(CLAY_IDI("systrayicon", n), { .layout = { .sizing = { CLAY_SIZING_FIXED(i->w), CLAY_SIZING_FIXED(i->h) } } }) {}
			}
		}
	}
}

static bool
ui_bar_modules_clicksystray(struct Module *mod, Monitor *m, int child, unsigned int button, unsigned int state)
{
	static int xtest = -1;
	Window root = DefaultRootWindow(dpy), r, c;
	int rx, ry, x, y;
	unsigned int mask;
	Client *i;

	if (xtest < 0)
		xtest = XTestQueryExtension(dpy, &x, &x, &x, &x);
	for (i = systray ? systray->icons : NULL; i && child > 0; i = i->next, child--);
	if (!xtest || !i || !XQueryPointer(dpy, root, &r, &c, &rx, &ry, &x, &y, &mask))
		return false;
	XWarpPointer(dpy, None, i->win, 0, 0, 0, 0, i->w / 2, i->h / 2);
	XTestFakeButtonEvent(dpy, button, True, CurrentTime);
	XTestFakeButtonEvent(dpy, button, False, CurrentTime);
	XWarpPointer(dpy, None, root, 0, 0, 0, 0, rx, ry);
	XFlush(dpy);
	return true;
}


Module
ui_bar_modules_systray(void)
{
	return (Module){
		.name = "systray",
		.layoutfunc = ui_bar_modules_layoutsystray,
		.clickfunc = ui_bar_modules_clicksystray,
		.monitormode = ModuleMonitorModeMain,
		.drawonce = true,
		.updateinterval = 0,
	};
}

void
ui_bar_modules_setsystray(Module *modules[ModuleGroupLast])
{
	Module *mod;
	Style icon;

	showsystray = 0;
	for (int g = 0; g < ModuleGroupLast; g++) {
		for (int i = 0; i < dynarray_length(modules[g]); i++) {
			mod = &modules[g][i];
			if (mod->layoutfunc != ui_bar_modules_layoutsystray)
				continue;
			showsystray = 1;
			icon = ui_bar_modules_style(mod, "icon");
			setsystrayiconsize(icon.width ? icon.width : 16, icon.height ? icon.height : 16);
			systraymonitormode = mod->monitormode;
			return;
		}
	}
}
