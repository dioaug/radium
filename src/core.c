#include <X11/Xatom.h>
#include <X11/Xproto.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/extensions/shape.h>
#include <X11/extensions/Xrender.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "core.h"
#include "compositor/compositor.h"
#include "ui/bar/bar.h"
#include "ui/bar/modules/systray.h"
#include "ui/errors.h"
#include "ui/styles.h"
#include "config.h"
#include "util.h"
#include "hotreload.h"
#include "layouts.h"
#include "scratchpads.h"
#include "../lib/dynarray/dynarray.h"
#ifdef XINERAMA
#include <X11/extensions/Xinerama.h>
#endif /* XINERAMA */

/* variables */
static const char broken[] = "broken";
static int screen;
static int sw, sh;           /* X display screen geometry width, height */
static int (*xerrorxlib)(Display *, XErrorEvent *);
static unsigned int numlockmask = 0;
static unsigned int modkey;
int resizestep;
int borderwidth;
int compositing;
int compositorbackend;
static void (*handler[LASTEvent]) (XEvent *) = {
	[ButtonPress] = buttonpress,
	[ButtonRelease] = buttonrelease,
	[ClientMessage] = clientmessage,
	[ConfigureRequest] = configurerequest,
	[ConfigureNotify] = configurenotify,
	[DestroyNotify] = destroynotify,
	[EnterNotify] = enternotify,
	[Expose] = expose,
	[FocusIn] = focusin,
	[KeyPress] = keypress,
	[LeaveNotify] = leavenotify,
	[MappingNotify] = mappingnotify,
	[MapRequest] = maprequest,
	[MotionNotify] = motionnotify,
	[PropertyNotify] = propertynotify,
	[ResizeRequest] = resizerequest,
	[UnmapNotify] = unmapnotify
};
static Atom wmatom[WMLast];
Atom netatom[NetLast];
static int running = 1, reloading;
Cur *cursor[CurLast];
//  static Clr **scheme;
Monitor *mons, *selmon;
static Window root, wmcheckwin;

static int hasshape;
static const int edgecursor[16] = {
	[EdgeTop|EdgeLeft] = CurResizeTL,
	[EdgeTop] = CurResizeT,
	[EdgeTop|EdgeRight] = CurResizeTR,
	[EdgeRight] = CurResizeR,
	[EdgeBottom|EdgeRight] = CurResizeBR,
	[EdgeBottom] = CurResizeB,
	[EdgeBottom|EdgeLeft] = CurResizeBL,
	[EdgeLeft] = CurResizeL,
};

/* button definitions */
/* click can be ClkTagBar, ClkClientWin, ClkClientBorder, or ClkRootWin */
static const Button buttons[] = {
	/* click                event mask      button          function        argument */
	{ ClkClientWin,         MODKEY,         Button1,        movemouse,      {0} },
	{ ClkClientWin,         MODKEY,         Button2,        togglefloating, {0} },
	{ ClkClientWin,         MODKEY,         Button3,        resizemouse,    {0} },
	{ ClkClientBorder,      0,              Button1,        resizemouse,    {0} },
	{ ClkTagBar,            0,              Button1,        view,           {0} },
	{ ClkTagBar,            0,              Button3,        toggleview,     {0} },
	{ ClkTagBar,            MODKEY,         Button1,        tag,            {0} },
	{ ClkTagBar,            MODKEY,         Button3,        toggletag,      {0} },
};

Display *dpy;
Visual *visual;
int depth;
Colormap cmap;

Drw *drw;

Tag tags[MAXTAGS];
unsigned int ntags;

static Key *keybinds;

typedef struct {
	int fd;
	void (*func)(int fd);
} Watch;

static Watch *watches;
static Client *hovered;

/* function implementations */
int
addtag(const char *id, const char *title, const char *layout, const Layout *mode)
{
	if (ntags >= MAXTAGS || tagindex(id) >= 0)
		return 0;
	tags[ntags].id = estrdup(id);
	tags[ntags].title = estrdup(title);
	tags[ntags].layout = layout ? estrdup(layout) : NULL;
	tags[ntags].mode = mode;
	ntags++;
	return 1;
}

void
pertagdefaults(Pertag *p, unsigned int i)
{
	const Layout *mode = i > MAXTAGS ? spmode(i - MAXTAGS - 1) : i && i <= ntags ? tags[i - 1].mode : NULL;

	p->nmasters[i] = nmaster;
	p->mfacts[i] = mfact;
	p->sellts[i] = 0;
	p->ltidxs[i][0] = taglayout(i);
	p->ltidxs[i][1] = &layouts[1 % nlayouts];
	p->modes[i] = mode ? 1u << (mode - modes) : 0;
	p->showbars[i] = showbar;
	p->sel[i] = NULL;
	p->createfconly[i] = 0;
	p->dividers[i].n[0] = p->dividers[i].n[1] = 0;
}

static unsigned int
retagmask(unsigned int mask, const int *map, unsigned int n)
{
	unsigned int i, r = 0;

	for (i = 0; i < n; i++)
		if (mask & 1 << i && map[i] >= 0)
			r |= 1 << map[i];
	return r;
}

static unsigned int
retagpertag(unsigned int tag, const int *map, unsigned int n, unsigned int fallback)
{
	if (!tag)
		return 0;
	return tag <= n && map[tag - 1] >= 0 ? map[tag - 1] + 1 : fallback;
}

static void
copyslot(Pertag *dst, unsigned int d, const Pertag *src, unsigned int s)
{
	dst->nmasters[d] = src->nmasters[s];
	dst->mfacts[d] = src->mfacts[s];
	dst->sellts[d] = src->sellts[s];
	dst->ltidxs[d][0] = src->ltidxs[s][0];
	dst->ltidxs[d][1] = src->ltidxs[s][1];
	dst->modes[d] = src->modes[s];
	dst->showbars[d] = src->showbars[s];
	dst->sel[d] = src->sel[s];
	dst->createfconly[d] = src->createfconly[s];
	dst->dividers[d] = src->dividers[s];
}

void
applyconfig(Tag *old, unsigned int n)
{
	int map[MAXTAGS], spmap[MAXSCRATCHPADS];
	unsigned int i, j, k, cur, nsp;
	Pertag p;
	Monitor *m;
	Client *c;

	ui_bar_setup();
	if (!ntags)
		for (i = 0; i < ndefaulttags; i++)
			addtag(defaulttags[i], defaulttags[i], NULL, NULL);
	for (i = 0; i < n; i++)
		map[i] = tagindex(old[i].id);
	nsp = remapscratchpads(spmap);
	for (m = mons; m; m = m->next) {
		for (i = 0; i < 2; i++)
			if (!(m->tagset[i] = retagmask(m->tagset[i], map, n)))
				m->tagset[i] = 1;
		p = *m->pertag;
		if (m->sp)
			p.curtag = m->sptag;
		if (!p.curtag)
			m->tagset[m->seltags] = TAGMASK;
		for (j = 0; j < ntags; j++) {
			for (i = 0; i < n && map[i] != (int)j; i++);
			if (i == n)
				pertagdefaults(m->pertag, j + 1);
			else
				copyslot(m->pertag, j + 1, &p, i + 1);
		}
		for (j = 0; j < nscratchpads; j++) {
			for (i = 0; i < nsp && spmap[i] != (int)j; i++);
			if (i == nsp)
				pertagdefaults(m->pertag, SPSLOT(j));
			else
				copyslot(m->pertag, SPSLOT(j), &p, SPSLOT(i));
		}
		for (j = 0; j < NSLOTS; j++)
			for (k = 0; k < 2; k++)
				m->pertag->ltidxs[j][k] = relayout(m->pertag->ltidxs[j][k], j);
		for (i = 0; !(m->tagset[m->seltags] & 1 << i); i++);
		cur = m->pertag->curtag = retagpertag(p.curtag, map, n, i + 1);
		m->pertag->prevtag = retagpertag(p.prevtag, map, n, cur);
		m->pertag->showbars[cur] = m->showbar;
		m->sp = m->ctx = m->sp && spmap[m->sp - 1] >= 0 ? spmap[m->sp - 1] + 1 : 0;
		if (m->sp) {
			m->sptag = cur;
			cur = m->pertag->curtag = SPSLOT(m->sp - 1);
		}
		loadslot(m, cur);
		for (c = m->clients; c; c = c->next) {
			if (c->sp && (c->sp = spmap[c->sp - 1] + 1))
				continue;
			if (!(c->tags = retagmask(c->tags, map, n)))
				c->tags = m->tagset[m->seltags];
		}
	}
	for (i = 0; i < n; i++) {
		free(old[i].id);
		free(old[i].title);
		free(old[i].layout);
	}
	freeoldlayouts();
	setnumdesktops();
	setdesktopnames();
	updatecurrentdesktop();
	updateborders();
	focus(NULL);
	arrange(NULL);
	for (m = mons; m; m = m->next)
		if (m->sp)
			restack(m);
	compositor_enable(compositing, compositorbackend);
	ui_errors_hold(0);
	ui_bar_hold(0);
	updatesystray(0);
}

void
applyrules(Client *c)
{
	const char *class, *instance;
	unsigned int i;
	const Rule *r;
	Monitor *m;
	XClassHint ch = { NULL, NULL };

	/* rule matching */
	c->isfloating = 0;
	c->tags = 0;
	XGetClassHint(dpy, c->win, &ch);
	class    = ch.res_class ? ch.res_class : broken;
	instance = ch.res_name  ? ch.res_name  : broken;

	for (i = 0; i < nrules; i++) {
		r = &rules[i];
		if ((!r->title || strstr(c->name, r->title))
		&& (!r->rclass || strstr(class, r->rclass))
		&& (!r->instance || strstr(instance, r->instance)))
		{
			c->isfloating = r->isfloating;
			c->tags |= r->tags;

			for (m = mons; m && m->num != r->monitor; m = m->next);
			if (m)
				c->mon = m;
		}
	}
	if (ch.res_class)
		XFree(ch.res_class);
	if (ch.res_name)
		XFree(ch.res_name);
	c->tags = c->tags & TAGMASK ? c->tags & TAGMASK : c->mon->tagset[c->mon->seltags];
}

int
applysizehints(Client *c, int *x, int *y, int *w, int *h, int *bw, int interact)
{
	int baseismin;
	Monitor *m = c->mon;

	/* set minimum possible */
	*w = MAX(1, *w);
	*h = MAX(1, *h);
	if (interact) {
		if (*x > sw)
			*x = sw - WIDTH(c);
		if (*y > sh)
			*y = sh - HEIGHT(c);
		if (*x + *w + 2 * *bw < 0)
			*x = 0;
		if (*y + *h + 2 * *bw < 0)
			*y = 0;
	} else {
		if (*x >= m->wx + m->ww)
			*x = m->wx + m->ww - WIDTH(c);
		if (*y >= m->wy + m->wh)
			*y = m->wy + m->wh - HEIGHT(c);
		if (*x + *w + 2 * *bw <= m->wx)
			*x = m->wx;
		if (*y + *h + 2 * *bw <= m->wy)
			*y = m->wy;
	}
	if (*h < ui_bar.dimensions.height)
		*h = ui_bar.dimensions.height;
	if (*w < ui_bar.dimensions.height)
		*w = ui_bar.dimensions.height;
	if (resizehints || c->isfloating || !clientlayout(c)->arrange) {
		if (!c->hintsvalid)
			updatesizehints(c);
		/* see last two sentences in ICCCM 4.1.2.3 */
		baseismin = c->basew == c->minw && c->baseh == c->minh;
		if (!baseismin) { /* temporarily remove base dimensions */
			*w -= c->basew;
			*h -= c->baseh;
		}
		/* adjust for aspect limits */
		if (c->mina > 0 && c->maxa > 0) {
			if (c->maxa < (float)*w / *h)
				*w = *h * c->maxa + 0.5;
			else if (c->mina < (float)*h / *w)
				*h = *w * c->mina + 0.5;
		}
		if (baseismin) { /* increment calculation requires this */
			*w -= c->basew;
			*h -= c->baseh;
		}
		/* adjust for increment value */
		if (c->incw)
			*w -= *w % c->incw;
		if (c->inch)
			*h -= *h % c->inch;
		/* restore base dimensions */
		*w = MAX(*w + c->basew, c->minw);
		*h = MAX(*h + c->baseh, c->minh);
		if (c->maxw)
			*w = MIN(*w, c->maxw);
		if (c->maxh)
			*h = MIN(*h, c->maxh);
	}
	return *x != c->x || *y != c->y || *w != c->w || *h != c->h || *bw != c->bw;
}

static int
squared(Client *c)
{
	return c->isfullscreen || (clientlayout(c)->arrange == maximized && !c->isfloating);
}

const Layout *
clientlayout(Client *c)
{
	Monitor *m = c->mon;
	unsigned int slot;
	const Layout *mode;

	if (c->sp == m->ctx)
		return LAYOUT(m);
	slot = c->sp ? SPSLOT(c->sp - 1) : m->sptag;
	mode = topmode(m->pertag->modes[slot]);
	return mode ? mode : m->pertag->ltidxs[slot][m->pertag->sellts[slot]];
}

void
loadslot(Monitor *m, unsigned int slot)
{
	m->nmaster = m->pertag->nmasters[slot];
	m->mfact = m->pertag->mfacts[slot];
	m->sellt = m->pertag->sellts[slot];
	m->lt[m->sellt] = m->pertag->ltidxs[slot][m->sellt];
	m->lt[m->sellt ^ 1] = m->pertag->ltidxs[slot][m->sellt ^ 1];
	m->mode = topmode(m->pertag->modes[slot]);
}

void
arrange(Monitor *m)
{
	if (m)
		showhide(m->stack);
	else for (m = mons; m; m = m->next)
		showhide(m->stack);
	if (m) {
		arrangemon(m);
		restack(m);
	} else for (m = mons; m; m = m->next)
		arrangemon(m);
}

static void
arrangelayer(Monitor *m)
{
	Client *c;

	m->lx = m->wx;
	m->ly = m->wy;
	m->lw = m->ww;
	m->lh = m->wh;
	strncpy(m->ltsymbol, LAYOUT(m)->symbol, sizeof m->ltsymbol);
	if (LAYOUT(m)->arrange != carousel) {
		carouselpeek(m, 0, NULL);
		carouselpeek(m, 1, NULL);
	}
	for (c = m->clients; c; c = c->next)
		c->laidout = 0;
	if (LAYOUT(m)->arrange) {
		LAYOUT(m)->arrange(m);
		placetiled(m);
	} else
		/* <>< case; rather than providing an arrange function and upsetting other logic that tests for its presence, simply add borders here */
		for (c = m->clients; c; c = c->next)
			if (ISACTIVE(c) && c->bw == 0)
				resize(c, c->x, c->y, c->w - 2*borderwidth, c->h - 2*borderwidth, borderwidth, 0);
	for (c = m->clients; c; c = c->next)
		if (c->sp == m->ctx && c->squared != squared(c))
			setborder(c, c == selmon->sel);
}

void
arrangemon(Monitor *m)
{
	unsigned int slot = m->pertag->curtag;
	int wx = m->wx, wy = m->wy, ww = m->ww, wh = m->wh;

	if (!m->sp) {
		arrangelayer(m);
		return;
	}
	m->ctx = 0;
	m->pertag->curtag = m->sptag;
	loadslot(m, m->sptag);
	arrangelayer(m);
	m->ctx = m->sp;
	m->pertag->curtag = slot;
	loadslot(m, slot);
	sparea(m, &m->wx, &m->wy, &m->ww, &m->wh);
	arrangelayer(m);
	m->wx = wx;
	m->wy = wy;
	m->ww = ww;
	m->wh = wh;
	spoverlay(m);
}

void
attach(Client *c)
{
	c->next = c->mon->clients;
	c->mon->clients = c;
}

void
attachbottom(Client *c)
{
	Client **tc;
	c->next = NULL;
	for (tc = &c->mon->clients; *tc; tc = &(*tc)->next);
	*tc = c;
}

void
attachstack(Client *c)
{
	c->snext = c->mon->stack;
	c->mon->stack = c;
}

void
buttonpress(XEvent *e)
{
	unsigned int click;
	Arg arg;
	Client *c;
	Monitor *m;
	XButtonPressedEvent *ev = &e->xbutton;

	if (ui_errors_buttonpress(e) || spbuttonpress(e))
		return;
	click = ClkRootWin;
	/* focus monitor if necessary */
	if ((m = wintomon(ev->window)) && m != selmon
		&& (focusonwheel || (ev->button != Button4 && ev->button != Button5))) {
		unfocus(selmon->sel, 1);
		selmon = m;
		focus(NULL);
	}
	if (ui_bar_buttonpress(e))
		return;
	if ((c = wintoclient(ev->window))) {
		if (focusonwheel || (ev->button != Button4 && ev->button != Button5))
			focus(c);
		XAllowEvents(dpy, ReplayPointer, CurrentTime);
		click = ClkClientWin;
	} else if ((c = resizewintoclient(ev->window))) {
		if (focusonwheel || (ev->button != Button4 && ev->button != Button5))
			focus(c);
		arg.ui = edgesat(c, ev->x_root, ev->y_root);
		if (!runbuttons(ClkClientBorder, &arg, ev->button, ev->state))
			runbuttons(ClkClientWin, NULL, ev->button, ev->state);
		return;
	} else if ((c = peektoclient(ev->window))) {
		if (focusonwheel || (ev->button != Button4 && ev->button != Button5)) {
			focus(c);
			restack(c->mon);
		}
		return;
	}
	runbuttons(click, NULL, ev->button, ev->state);
}

void
buttonrelease(XEvent *e)
{
	if (!ui_errors_buttonrelease(e))
		ui_bar_buttonrelease(e);
}

void
checkotherwm(void)
{
	xerrorxlib = XSetErrorHandler(xerrorstart);
	/* this causes an error if some other window manager is running */
	XSelectInput(dpy, DefaultRootWindow(dpy), SubstructureRedirectMask);
	XSync(dpy, False);
	XSetErrorHandler(xerror);
	XSync(dpy, False);
}

void
cleanup(void)
{
	Arg a = {.ui = ~0};
	Layout foo = { "", "", "", NULL };
	Monitor *m;
	size_t i;

	for (m = mons; m; m = m->next)
		closescratchpad(m);
	view(&a);
	selmon->lt[selmon->sellt] = &foo;
	selmon->mode = NULL;
	for (m = mons; m; m = m->next)
		while (m->stack)
			unmanage(m->stack, 0);
	XUngrabKey(dpy, AnyKey, AnyModifier, root);
	while (mons)
		cleanupmon(mons);

	cleanupsystray();
	ui_errors_cleanup();

	for (i = 0; i < CurLast; i++)
		drw_cur_free(drw, cursor[i]);
//  for (i = 0; i < LENGTH(colors) + 1; i++)
// 	 free(scheme[i]);
//  free(scheme);
	ui_bar_cleanup();
	ui_styles_cleanup();
	cleartags();
	clearscratchpads();
	clearlayouts();
	dynarray_destroy(keybinds);
	if (watches)
		dynarray_destroy(watches);
	watches = NULL;
    // free(threads);
	XDestroyWindow(dpy, wmcheckwin);
	drw_free(drw);
	compositor_cleanup();
	XSync(dpy, False);
	XSetInputFocus(dpy, PointerRoot, RevertToPointerRoot, CurrentTime);
	XDeleteProperty(dpy, root, netatom[NetActiveWindow]);
}

void
cleanupmon(Monitor *mon)
{
	Monitor *m;
	unsigned int i;

	if (mon == mons)
		mons = mons->next;
	else {
		for (m = mons; m && m->next != mon; m = m->next);
		m->next = mon->next;
	}
	drw_detach(drw, mon->barwin);
	XUnmapWindow(dpy, mon->barwin);
	XDestroyWindow(dpy, mon->barwin);
	for (i = 0; i < LENGTH(mon->peekwin); i++)
		if (mon->peekwin[i])
			XDestroyWindow(dpy, mon->peekwin[i]);
	if (mon->spoverlay)
		XDestroyWindow(dpy, mon->spoverlay);
	free(mon->pertag);
	free(mon);
}

void
cleartags(void)
{
	unsigned int i;

	for (i = 0; i < ntags; i++) {
		free(tags[i].id);
		free(tags[i].title);
		free(tags[i].layout);
	}
	ntags = 0;
}

void
clientmessage(XEvent *e)
{
	XClientMessageEvent *cme = &e->xclient;
	Client *c = wintoclient(cme->window);
	unsigned int i;

	if (systrayclientmessage(e))
		return;
	if (!c)
		return;
	if (cme->message_type == netatom[NetWMState]) {
		if (cme->data.l[1] == netatom[NetWMFullscreen]
		|| cme->data.l[2] == netatom[NetWMFullscreen])
			setfullscreen(c, (cme->data.l[0] == 1 /* _NET_WM_STATE_ADD    */
				|| (cme->data.l[0] == 2 /* _NET_WM_STATE_TOGGLE */ && !c->isfullscreen)));
	} else if (cme->message_type == wmatom[WMChangeState]) {
		if (cme->data.l[0] == IconicState)
			setclientstate(c, c == selmon->sel ? NormalState : IconicState);
	} else if (cme->message_type == netatom[NetActiveWindow]) {
		if (c->sp) {
			selmon = c->mon;
			if (selmon->sp != c->sp)
				togglescratchpad(c->sp - 1);
			focus(c);
			restack(selmon);
			return;
		}
		for (i = 0; i < ntags && !((1 << i) & c->tags); i++);
		if (i < ntags) {
			const Arg a = {.ui = 1 << i};
			selmon = c->mon;
			view(&a);
			focus(c);
			restack(selmon);
		}
	}
}

void
configure(Client *c)
{
	XConfigureEvent ce;

	ce.type = ConfigureNotify;
	ce.display = dpy;
	ce.event = c->win;
	ce.window = c->win;
	ce.x = c->x;
	ce.y = c->y;
	ce.width = c->w;
	ce.height = c->h;
	ce.border_width = c->bw;
	ce.above = None;
	ce.override_redirect = False;
	XSendEvent(dpy, c->win, False, StructureNotifyMask, (XEvent *)&ce);
}

void
configurenotify(XEvent *e)
{
	Monitor *m;
	Client *c;
	XConfigureEvent *ev = &e->xconfigure;
	int dirty;

	/* TODO: updategeom handling sucks, needs to be simplified */
	if (ev->window == root) {
		dirty = (sw != ev->width || sh != ev->height);
		sw = ev->width;
		sh = ev->height;
		if (updategeom() || dirty) {
			drw_resize(drw, sw, ui_bar.dimensions.height);
			updatebars();
			for (m = mons; m; m = m->next) {
				for (c = m->clients; c; c = c->next)
					if (c->isfullscreen)
						resizeclient(c, m->mx, m->my, m->mw, m->mh, 0);
				// resizebarwin(m);
			}
			focus(NULL);
			arrange(NULL);
		}
	}
}

void
configurerequest(XEvent *e)
{
	Client *c;
	Monitor *m;
	XConfigureRequestEvent *ev = &e->xconfigurerequest;
	XWindowChanges wc;

	if ((c = wintoclient(ev->window))) {
		if (ev->value_mask & CWBorderWidth)
			c->bw = ev->border_width;
		else if (c->isfloating || !clientlayout(c)->arrange) {
			m = c->mon;
			if (ev->value_mask & CWX) {
				c->oldx = c->x;
				c->x = m->mx + ev->x;
			}
			if (ev->value_mask & CWY) {
				c->oldy = c->y;
				c->y = m->my + ev->y;
			}
			if (ev->value_mask & CWWidth) {
				c->oldw = c->w;
				c->w = ev->width;
			}
			if (ev->value_mask & CWHeight) {
				c->oldh = c->h;
				c->h = ev->height;
			}
			if ((c->x + c->w) > m->mx + m->mw && c->isfloating)
				c->x = m->mx + (m->mw / 2 - WIDTH(c) / 2); /* center in x direction */
			if ((c->y + c->h) > m->my + m->mh && c->isfloating)
				c->y = m->my + (m->mh / 2 - HEIGHT(c) / 2); /* center in y direction */
			if ((ev->value_mask & (CWX|CWY)) && !(ev->value_mask & (CWWidth|CWHeight)))
				configure(c);
			if (ISVISIBLE(c))
				XMoveResizeWindow(dpy, c->win, c->x, c->y, c->w, c->h);
		} else
			configure(c);
		updateresizewin(c);
	} else {
		wc.x = ev->x;
		wc.y = ev->y;
		wc.width = ev->width;
		wc.height = ev->height;
		wc.border_width = ev->border_width;
		wc.sibling = ev->above;
		wc.stack_mode = ev->detail;
		XConfigureWindow(dpy, ev->window, ev->value_mask, &wc);
	}
	XSync(dpy, False);
}

Monitor *
createmon(void)
{
	Monitor *m;
	unsigned int i;

	m = ecalloc(1, sizeof(Monitor));
	m->tagset[0] = m->tagset[1] = 1;
	m->mfact = mfact;
	m->nmaster = nmaster;
	m->showbar = showbar;
	m->topbar = topbar;
	m->pertag = ecalloc(1, sizeof(Pertag));
	m->pertag->curtag = m->pertag->prevtag = 1;

	for (i = 0; i < NSLOTS; i++)
		pertagdefaults(m->pertag, i);

	m->lt[0] = m->pertag->ltidxs[1][0];
	m->lt[1] = m->pertag->ltidxs[1][1];
	m->mode = topmode(m->pertag->modes[1]);
	strncpy(m->ltsymbol, m->lt[0]->symbol, sizeof m->ltsymbol);
	return m;
}

void
destroynotify(XEvent *e)
{
	Client *c;
	XDestroyWindowEvent *ev = &e->xdestroywindow;

	if (systraydestroynotify(e))
		return;
	if ((c = wintoclient(ev->window)))
		unmanage(c, 1);
}

void
detach(Client *c)
{
	Client **tc;

	for (tc = &c->mon->clients; *tc && *tc != c; tc = &(*tc)->next);
	*tc = c->next;
}

void
detachstack(Client *c)
{
	Client **tc, *t;

	for (tc = &c->mon->stack; *tc && *tc != c; tc = &(*tc)->snext);
	*tc = c->snext;

	if (c == c->mon->sel) {
		for (t = c->mon->stack; t && !ISACTIVE(t); t = t->snext);
		c->mon->sel = t;
	}
}

Monitor *
dirtomon(int dir)
{
	Monitor *m = NULL;

	if (dir > 0) {
		if (!(m = selmon->next))
			m = mons;
	} else if (selmon == mons)
		for (m = mons; m->next; m = m->next);
	else
		for (m = mons; m->next != selmon; m = m->next);
	return m;
}

unsigned int
edgesat(Client *c, int x, int y)
{
	int m = resizepx;
	int t = m + c->bw;
	int k = 3 * t;
	int x1 = c->x - m, y1 = c->y - m;
	int x2 = c->x + WIDTH(c) + m, y2 = c->y + HEIGHT(c) + m;
	unsigned int h, v;

	h = x < x1 + t ? EdgeLeft : x >= x2 - t ? EdgeRight : 0;
	v = y < y1 + t ? EdgeTop : y >= y2 - t ? EdgeBottom : 0;
	if (h && !v)
		v = y < y1 + k ? EdgeTop : y >= y2 - k ? EdgeBottom : 0;
	else if (v && !h)
		h = x < x1 + k ? EdgeLeft : x >= x2 - k ? EdgeRight : 0;
	return h | v;
}

void
enternotify(XEvent *e)
{
	ui_bar_enternotify(e);
	updatehover();
}

void
expose(XEvent *e)
{
	if (!ui_errors_expose(e))
		ui_bar_expose(e);
}

void
focus(Client *c)
{
	if (!c || !ISACTIVE(c))
		for (c = selmon->stack; c && !ISACTIVE(c); c = c->snext);
	if (selmon->sel && selmon->sel != c)
		unfocus(selmon->sel, 0);
	if (c) {
		if (c->mon != selmon)
			selmon = c->mon;
		if (c->isurgent)
			seturgent(c, 0);
		if (c->isiconic)
			setclientstate(c, NormalState);
		detachstack(c);
		attachstack(c);
		grabbuttons(c, 1);
		setborder(c, 1);
		setfocus(c);
	} else {
		XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
		XDeleteProperty(dpy, root, netatom[NetActiveWindow]);
	}
	selmon->sel = c;
	selmon->pertag->sel[selmon->pertag->curtag] = c;
	if (LAYOUT(selmon)->arrange == maximized || LAYOUT(selmon)->arrange == carousel)
		arrangemon(selmon);
	ui_bar_drawall();
}

void
focusdir(const Arg *arg)
{
	Client *s = selmon->sel, *f = NULL, *c, *next, *l, *r;

	if (!s)
		return;

	if (LAYOUT(selmon)->arrange == carousel && !s->isfloating) {
		carouselsides(s, &l, &r);
		if ((f = arg->i == 0 || arg->i == 3 ? l : r)) {
			focus(f);
			restack(f->mon);
		}
		return;
	}

	if (LAYOUT(selmon)->arrange == maximized) {
		int d;
		switch (arg->i) {
		case 0:
		case 3:
			d = -1;
			break;
		default:
		case 1:
		case 2:
			d = +1;
			break;
		}
		const Arg a = {.i = d};
		focusstack(&a);
		return;
	}

	unsigned int score = -1;
	unsigned int client_score;
	int dist;
	int dirweight = 20;
	int isfloating = s->isfloating;

	next = s->next;
	if (!next)
		next = s->mon->clients;
	for (c = next; c != s; c = next) {

		next = c->next;
		if (!next)
			next = s->mon->clients;

		if (!ISACTIVE(c) || c->isfloating != isfloating) // || HIDDEN(c)
			continue;

		switch (arg->i) {
		case 0: // left
			dist = s->x - c->x - c->w;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->ww)) +
				abs(s->y - c->y);
			break;
		case 1: // right
			dist = c->x - s->x - s->w;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->ww)) +
				abs(c->y - s->y);
			break;
		case 2: // up
			dist = s->y - c->y - c->h;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->wh)) +
				abs(s->x - c->x);
			break;
		default:
		case 3: // down
			dist = c->y - s->y - s->h;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->wh)) +
				abs(c->x - s->x);
			break;
		}

		if (((arg->i == 0 || arg->i == 2) && client_score <= score) || client_score < score) {
			score = client_score;
			f = c;
		}
	}

	if (f && f != s) {
		focus(f);
		restack(f->mon);
	}
}

void
focusstack(const Arg *arg)
{
	Client *c = NULL, *i;

	if (!selmon->sel || (selmon->sel->isfullscreen && lockfullscreen))
		return;
	if (arg->i > 0) {
		for (c = selmon->sel->next; c && !ISACTIVE(c); c = c->next);
		if (!c)
			for (c = selmon->clients; c && !ISACTIVE(c); c = c->next);
	} else {
		for (i = selmon->clients; i != selmon->sel; i = i->next)
			if (ISACTIVE(i))
				c = i;
		if (!c)
			for (; i; i = i->next)
				if (ISACTIVE(i))
					c = i;
	}
	if (c) {
		focus(c);
		restack(selmon);
	}
}

/* there are some broken focus acquiring clients needing extra handling */
void
focusin(XEvent *e)
{
	XFocusChangeEvent *ev = &e->xfocus;

	if (selmon->sel && ev->window != selmon->sel->win)
		setfocus(selmon->sel);
}

void
focusmon(const Arg *arg)
{
	Monitor *m;

	if (!mons->next)
		return;
	if ((m = dirtomon(arg->i)) == selmon)
		return;
	closescratchpad(selmon);
	unfocus(selmon->sel, 0);
	selmon = m;
	focus(NULL);
	if (selmon->sel)
		XWarpPointer(dpy, None, selmon->sel->win, 0, 0, 0, 0, selmon->sel->w/2, selmon->sel->h/2);
}

Atom
getatomprop(Client *c, Atom prop)
{
	int di;
	unsigned long dl;
	unsigned char *p = NULL;
	Atom da, atom = None;

	/* FIXME getatomprop should return the number of items and a pointer to
	* the stored data instead of this workaround */
	Atom req = XA_ATOM;
	if (prop == xatom[XembedInfo])
		req = xatom[XembedInfo];

	if (XGetWindowProperty(dpy, c->win, prop, 0L, sizeof atom, False, req,
		&da, &di, &dl, &dl, &p) == Success && p) {
		atom = *(Atom *)p;
		if (da == xatom[XembedInfo] && dl == 2)
			atom = ((Atom *)p)[1];
		XFree(p);
	}
	return atom;
}

Key *
getkeybinds(void)
{
	return keybinds;
}

int
getrootptr(int *x, int *y)
{
	int di;
	unsigned int dui;
	Window dummy;

	return XQueryPointer(dpy, root, &dummy, &dummy, x, y, &di, &di, &dui);
}

long
getstate(Window w)
{
	int format;
	long result = -1;
	unsigned char *p = NULL;
	unsigned long n, extra;
	Atom real;

	if (XGetWindowProperty(dpy, w, wmatom[WMState], 0L, 2L, False, wmatom[WMState],
		&real, &format, &n, &extra, (unsigned char **)&p) != Success)
		return -1;
	if (n != 0)
		result = *p;
	XFree(p);
	return result;
}

int
gettextprop(Window w, Atom atom, char *text, unsigned int size)
{
	char **list = NULL;
	int n;
	XTextProperty name;

	if (!text || size == 0)
		return 0;
	text[0] = '\0';
	if (!XGetTextProperty(dpy, w, &name, atom) || !name.nitems)
		return 0;
	if (name.encoding == XA_STRING) {
		strncpy(text, (char *)name.value, size - 1);
	} else if (XmbTextPropertyToTextList(dpy, &name, &list, &n) >= Success && n > 0 && *list) {
		strncpy(text, *list, size - 1);
		XFreeStringList(list);
	}
	text[size - 1] = '\0';
	XFree(name.value);
	return 1;
}

void
grabbuttons(Client *c, int focused)
{
	updatenumlockmask();
	{
		unsigned int i, j;
		unsigned int modifiers[] = { 0, LockMask, numlockmask, numlockmask|LockMask };
		XUngrabButton(dpy, AnyButton, AnyModifier, c->win);
		if (!focused)
			XGrabButton(dpy, AnyButton, AnyModifier, c->win, False,
				BUTTONMASK, GrabModeSync, GrabModeSync, None, None);
		for (i = 0; i < LENGTH(buttons); i++)
			if (buttons[i].click == ClkClientWin)
				for (j = 0; j < LENGTH(modifiers); j++)
					XGrabButton(dpy, buttons[i].button,
						modmask(buttons[i].mask) | modifiers[j],
						c->win, False, BUTTONMASK,
						GrabModeAsync, GrabModeSync, None, None);
	}
}

void
grabkeys(void)
{
	updatenumlockmask();
	{
		unsigned int i, j, k;
		unsigned int modifiers[] = { 0, LockMask, numlockmask, numlockmask|LockMask };
		int start, end, skip;
		KeySym *syms;

		XUngrabKey(dpy, AnyKey, AnyModifier, root);
		XDisplayKeycodes(dpy, &start, &end);
		syms = XGetKeyboardMapping(dpy, start, end - start + 1, &skip);
		if (!syms)
			return;
		for (k = start; k <= end; k++)
			for (i = 0; i < dynarray_length(keybinds); i++)
				/* skip modifier codes, we do that ourselves */
				if (keybinds[i].keysym == syms[(k - start) * skip])
					for (j = 0; j < LENGTH(modifiers); j++)
						XGrabKey(dpy, k,
							modmask(keybinds[i].mod) | modifiers[j],
							root, True,
							GrabModeAsync, GrabModeAsync);
		XFree(syms);
	}
}

void
incnmaster(const Arg *arg)
{
	if (splocked(selmon))
		return;
	selmon->nmaster = selmon->pertag->nmasters[selmon->pertag->curtag] = MAX(selmon->nmaster + arg->i, 0);
	arrange(selmon);

}

#ifdef XINERAMA
static int
isuniquegeom(XineramaScreenInfo *unique, size_t n, XineramaScreenInfo *info)
{
	while (n--)
		if (unique[n].x_org == info->x_org && unique[n].y_org == info->y_org
		&& unique[n].width == info->width && unique[n].height == info->height)
			return 0;
	return 1;
}
#endif /* XINERAMA */

void
keypress(XEvent *e)
{
	unsigned int i;
	KeySym keysym;
	XKeyEvent *ev;

	ev = &e->xkey;
	keysym = XKeycodeToKeysym(dpy, (KeyCode)ev->keycode, 0);
	for (i = 0; i < dynarray_length(keybinds); i++)
		if (keysym == keybinds[i].keysym
		&& CLEANMASK(modmask(keybinds[i].mod)) == CLEANMASK(ev->state)
		&& keybinds[i].func) {
			keybinds[i].func(&(keybinds[i].arg));
			return;
		}
}

void
leavenotify(XEvent *e)
{
	ui_bar_leavenotify(e);
	updatehover();
}

void
killclient(const Arg *arg)
{
	if (!selmon->sel)
		return;

	if (!sendevent(selmon->sel->win, wmatom[WMDelete], NoEventMask, wmatom[WMDelete], CurrentTime, 0 , 0, 0)) {
		XGrabServer(dpy);
		XSetErrorHandler(xerrordummy);
		XSetCloseDownMode(dpy, DestroyAll);
		XKillClient(dpy, selmon->sel->win);
		XSync(dpy, False);
		XSetErrorHandler(xerror);
		XUngrabServer(dpy);
	}
}

void
manage(Window w, XWindowAttributes *wa)
{
	Client *c, *t = NULL;
	Window trans = None;
	XWindowChanges wc;
	XWMHints *wmh;

	c = ecalloc(1, sizeof(Client));
	c->win = w;
	/* geometry */
	c->x = c->oldx = wa->x;
	c->y = c->oldy = wa->y;
	c->w = c->oldw = wa->width;
	c->h = c->oldh = wa->height;
	c->oldbw = wa->border_width;

	updatetitle(c);
	if (XGetTransientForHint(dpy, w, &trans) && (t = wintoclient(trans))) {
		c->mon = t->mon;
		c->tags = t->tags;
		c->sp = t->sp;
	} else if ((c->sp = spmatch(w))) {
		c->mon = spmonitor(c->sp);
	} else {
		c->mon = selmon;
		applyrules(c);
		if (c->mon->sp && !splocked(c->mon))
			c->sp = c->mon->sp;
	}
	if (c->sp)
		c->tags = 0;

	if (c->x + WIDTH(c) > c->mon->wx + c->mon->ww)
		c->x = c->mon->wx + c->mon->ww - WIDTH(c);
	if (c->y + HEIGHT(c) > c->mon->wy + c->mon->wh)
		c->y = c->mon->wy + c->mon->wh - HEIGHT(c);
	c->x = MAX(c->x, c->mon->wx);
	c->y = MAX(c->y, c->mon->wy);
	c->bw = borderwidth;

	wc.border_width = c->bw;
	XConfigureWindow(dpy, w, CWBorderWidth, &wc);
	setborder(c, 0);
	configure(c); /* propagates border_width, if size doesn't change */
	updatewindowtype(c);
	updatesizehints(c);
	updatewmhints(c);
	c->x = c->mon->mx + (c->mon->mw - WIDTH(c)) / 2;
	c->y = c->mon->my + (c->mon->mh - HEIGHT(c)) / 2;
	XSelectInput(dpy, w, EnterWindowMask|LeaveWindowMask|FocusChangeMask|PropertyChangeMask|StructureNotifyMask);
	grabbuttons(c, 0);
	if (!c->isfloating)
		c->isfloating = c->oldstate = trans != None || c->isfixed
			|| selmon->pertag->createfconly[selmon->pertag->curtag];
	if (c->isfloating)
		XRaiseWindow(dpy, c->win);
	attachbottom(c);
	attachstack(c);
	XChangeProperty(dpy, root, netatom[NetClientList], XA_WINDOW, 32, PropModeAppend,
		(unsigned char *) &(c->win), 1);
	XMoveResizeWindow(dpy, c->win, c->x + 2 * sw, c->y, c->w, c->h); /* some windows require this */
	if ((wmh = XGetWMHints(dpy, w))) {
		if ((wmh->flags & StateHint) && wmh->initial_state == IconicState)
			setclientstate(c, IconicState);
		XFree(wmh);
	}
	setclientstate(c, NormalState);
	if (ISACTIVE(c)) {
		if (c->mon == selmon)
			unfocus(selmon->sel, 0);
		c->mon->sel = c;
	}
	arrange(c->mon);
	XMapWindow(dpy, c->win);
	focus(NULL);
}

void
mappingnotify(XEvent *e)
{
	XMappingEvent *ev = &e->xmapping;

	XRefreshKeyboardMapping(ev);
	if (ev->request == MappingKeyboard)
		grabkeys();
}

void
maprequest(XEvent *e)
{
	static XWindowAttributes wa;
	XMapRequestEvent *ev = &e->xmaprequest;

	if (systraymaprequest(e))
		return;
	if (!XGetWindowAttributes(dpy, ev->window, &wa) || wa.override_redirect)
		return;
	if (!wintoclient(ev->window))
		manage(ev->window, &wa);
}

unsigned int
modmask(unsigned int mask)
{
	return mask & ModKeyMask ? (mask & ~ModKeyMask) | modkey : mask;
}

void
motionnotify(XEvent *e)
{
	XMotionEvent *ev = &e->xmotion;
	Client *c;

	if (ui_errors_motionnotify(e) || ui_bar_motionnotify(e))
		return;
	if ((c = resizewintoclient(ev->window)))
		XDefineCursor(dpy, c->resizewin, cursor[edgecursor[edgesat(c, ev->x_root, ev->y_root)]]->cursor);
}

void
movemouse(const Arg *arg)
{
	int x, y, ocx, ocy, nx, ny;
	Client *c;
	Monitor *m;
	XEvent ev;
	Time lasttime = 0;
	int carouselswapped = 0;

	if (!(c = selmon->sel) || splocked(selmon))
		return;
	if (c->isfullscreen) /* no support moving fullscreen windows by mouse */
		return;
	restack(selmon);
	ocx = c->x;
	ocy = c->y;
	if (XGrabPointer(dpy, root, False, MOUSEMASK, GrabModeAsync, GrabModeAsync,
		None, cursor[CurMove]->cursor, CurrentTime) != GrabSuccess)
		return;
	if (!getrootptr(&x, &y))
		return;
	do {
		XMaskEvent(dpy, MOUSEMASK|ExposureMask|SubstructureRedirectMask, &ev);
		switch(ev.type) {
		case ConfigureRequest:
		case Expose:
		case MapRequest:
			handler[ev.type](&ev);
			break;
		case MotionNotify:
			if ((ev.xmotion.time - lasttime) <= (1000 / 60))
				continue;
			lasttime = ev.xmotion.time;

			nx = ocx + (ev.xmotion.x - x);
			ny = ocy + (ev.xmotion.y - y);
			if (abs(selmon->wx - nx) < snap)
				nx = selmon->wx;
			else if (abs((selmon->wx + selmon->ww) - (nx + WIDTH(c))) < snap)
				nx = selmon->wx + selmon->ww - WIDTH(c);
			if (abs(selmon->wy - ny) < snap)
				ny = selmon->wy;
			else if (abs((selmon->wy + selmon->wh) - (ny + HEIGHT(c))) < snap)
				ny = selmon->wy + selmon->wh - HEIGHT(c);
			if (!LAYOUT(selmon)->arrange || c->isfloating)
				resize(c, nx, ny, c->w, c->h, c->bw, 1);
			else if (LAYOUT(selmon)->arrange || !c->isfloating) {
				if (!c->sp && (m = recttomon(ev.xmotion.x_root, ev.xmotion.y_root, 1, 1)) != selmon) {
					sendmon(c, m);
					selmon = m;
					focus(NULL);
				}

				Client *cc = c->mon->clients;
				while (1) {
					if (cc == 0) break;
					if(
					cc != c && !cc->isfloating && ISACTIVE(cc) &&
					(LAYOUT(c->mon)->arrange != carousel || cc == c->mon->peek[0] || cc == c->mon->peek[1]) &&
					ev.xmotion.x_root > cc->x &&
					ev.xmotion.x_root < cc->x + cc->w &&
					ev.xmotion.y_root > cc->y &&
					ev.xmotion.y_root < cc->y + cc->h ) {
						break;
					}

					cc = cc->next;
				}

				if (!cc)
					carouselswapped = 0;
				else if (!carouselswapped) {
					Client *cl1, *cl2, ocl1;
					
					if (!LAYOUT(selmon)->arrange) return;

					cl1 = c;
					cl2 = cc;
					ocl1 = *cl1;
					strcpy(cl1->name, cl2->name);
					cl1->win = cl2->win;
					cl1->x = cl2->x;
					cl1->y = cl2->y;
					cl1->w = cl2->w;
					cl1->h = cl2->h;
					
					cl2->win = ocl1.win;
					strcpy(cl2->name, ocl1.name);
					cl2->x = ocl1.x;
					cl2->y = ocl1.y;
					cl2->w = ocl1.w;
					cl2->h = ocl1.h;
					
					selmon->sel = cl2;

					c = cc;
					focus(c);
					
					arrange(cl1->mon);
					carouselswapped = LAYOUT(cl1->mon)->arrange == carousel;
				}
			}
			break;
		}
	} while (ev.type != ButtonRelease);
	XUngrabPointer(dpy, CurrentTime);
	if (!c->sp && (m = recttomon(c->x, c->y, c->w, c->h)) != selmon) {
		sendmon(c, m);
		selmon = m;
		focus(NULL);
	}
}

Client *
nexttiled(Client *c)
{
	for (; c && (c->isfloating || !ISACTIVE(c)); c = c->next);
	return c;
}

void
placedir(const Arg *arg)
{
	Client *s = selmon->sel, *f = NULL, *c, *next, *fprior, *sprior, *l, *r;

	if (!s || s->isfloating || splocked(selmon))
		return;

	unsigned int score = -1;
	unsigned int client_score;
	int dist;
	int dirweight = 20;

	next = s->next;
	if (!next)
		next = s->mon->clients;
	if (LAYOUT(s->mon)->arrange == carousel) {
		carouselsides(s, &l, &r);
		f = arg->i == 0 || arg->i == 3 ? l : r;
	} else for (c = next; c != s; c = next) {

		next = c->next;
		if (!next)
			next = s->mon->clients;

		if (!ISACTIVE(c)) // || HIDDEN(c)
			continue;

		switch (arg->i) {
		case 0: // left
			dist = s->x - c->x - c->w;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->ww)) +
				abs(s->y - c->y);
			break;
		case 1: // right
			dist = c->x - s->x - s->w;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->ww)) +
				abs(c->y - s->y);
			break;
		case 2: // up
			dist = s->y - c->y - c->h;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->wh)) +
				abs(s->x - c->x);
			break;
		default:
		case 3: // down
			dist = c->y - s->y - s->h;
			client_score =
				dirweight * MIN(abs(dist), abs(dist + s->mon->wh)) +
				abs(c->x - s->x);
			break;
		}

		if (((arg->i == 0 || arg->i == 2) && client_score <= score) || client_score < score) {
			score = client_score;
			f = c;
		}
	}

	if (f && f != s) {
		for (fprior = f->mon->clients; fprior && fprior->next != f; fprior = fprior->next);
		for (sprior = s->mon->clients; sprior && sprior->next != s; sprior = sprior->next);

		if (s == fprior) {
			next = f->next;
			if (sprior)
				sprior->next = f;
			else
				f->mon->clients = f;
			f->next = s;
			s->next = next;
		} else if (f == sprior) {
			next = s->next;
			if (fprior)
				fprior->next = s;
			else
				s->mon->clients = s;
			s->next = f;
			f->next = next;
		} else { // clients are not adjacent to each other
			next = f->next;
			f->next = s->next;
			s->next = next;
			if (fprior)
				fprior->next = s;
			else
				s->mon->clients = s;
			if (sprior)
				sprior->next = f;
			else
				f->mon->clients = f;
		}

		arrange(f->mon);
	}
}

void
pop(Client *c)
{
	detach(c);
	attach(c);
	focus(c);
	arrange(c->mon);
}

void
propertynotify(XEvent *e)
{
	Client *c;
	Window trans;
	XPropertyEvent *ev = &e->xproperty;

	if (systraypropertynotify(e))
		return;
	if (ev->state == PropertyDelete)
		return; /* ignore */
	else if ((c = wintoclient(ev->window))) {
		switch(ev->atom) {
		default: break;
		case XA_WM_TRANSIENT_FOR:
			if (!c->isfloating && (XGetTransientForHint(dpy, c->win, &trans)) &&
				(c->isfloating = (wintoclient(trans)) != NULL))
				arrange(c->mon);
			break;
		case XA_WM_NORMAL_HINTS:
			c->hintsvalid = 0;
			break;
		case XA_WM_HINTS:
			updatewmhints(c);
			ui_bar_drawall();
			break;
		}
		if (ev->atom == XA_WM_NAME || ev->atom == netatom[NetWMName]) {
			updatetitle(c);
			if (c == c->mon->sel)
				ui_bar_draw(c->mon);
		}
		if (ev->atom == netatom[NetWMWindowType])
			updatewindowtype(c);
	}
}

void
quit(const Arg *arg)
{
	running = 0;
}

Monitor *
recttomon(int x, int y, int w, int h)
{
	Monitor *m, *r = selmon;
	int a, area = 0;

	for (m = mons; m; m = m->next)
		if ((a = INTERSECT(x, y, w, h, m)) > area) {
			area = a;
			r = m;
		}
	return r;
}

void
reload(const Arg *arg)
{
	reloading = 1;
}

void
resize(Client *c, int x, int y, int w, int h, int bw, int interact)
{
	if (applysizehints(c, &x, &y, &w, &h, &bw, interact))
		resizeclient(c, x, y, w, h, bw);
}

void
resizebarwin(Monitor *m) {
	XMoveResizeWindow(dpy, m->barwin, m->wx, m->by, m->ww, ui_bar.dimensions.height);
}

void
resizeclient(Client *c, int x, int y, int w, int h, int bw)
{
	XWindowChanges wc;

	c->oldx = c->x; c->x = wc.x = x;
	c->oldy = c->y; c->y = wc.y = y;
	c->oldw = c->w; c->w = wc.width = w;
	c->oldh = c->h; c->h = wc.height = h;
	c->oldbw = c->bw; c->bw = wc.border_width = bw;
	XConfigureWindow(dpy, c->win, CWX|CWY|CWWidth|CWHeight|CWBorderWidth, &wc);
	configure(c);
	updateresizewin(c);
	XSync(dpy, False);
}

void
resizedir(const Arg *arg)
{
	if (selmon->sel && !splocked(selmon))
		resizetowards(selmon->sel, arg->i, resizestep);
}

void
resizemouse(const Arg *arg)
{
	int px, py, ox1, oy1, ox2, oy2, x1, y1, x2, y2, nx, ny, nw, nh, bw, tiled;
	int div[2] = { -1, -1 }, from[2] = { 0, 0 };
	unsigned int edges;
	Client *c;
	Monitor *m;
	XEvent ev;
	Time lasttime = 0;

	if (!(c = selmon->sel) || splocked(selmon))
		return;
	if (c->isfullscreen) /* no support resizing fullscreen windows by mouse */
		return;
	restack(selmon);
	if (!getrootptr(&px, &py))
		return;
	if (!(edges = arg ? arg->ui & (EdgeLeft|EdgeRight|EdgeTop|EdgeBottom) : 0))
		edges = (px < c->x + WIDTH(c) / 2 ? EdgeLeft : EdgeRight)
			| (py < c->y + HEIGHT(c) / 2 ? EdgeTop : EdgeBottom);
	if ((tiled = !c->isfloating && LAYOUT(selmon)->arrange)) {
		div[0] = tiledivider(c, 0, edges & EdgeLeft ? -1 : 1);
		div[1] = tiledivider(c, 1, edges & EdgeTop ? -1 : 1);
		if (div[0] < 0 && div[1] < 0)
			return;
		edges = (div[0] < 0 ? 0 : div[0] == c->tx - selmon->lx ? EdgeLeft : EdgeRight)
			| (div[1] < 0 ? 0 : div[1] == c->ty - selmon->ly ? EdgeTop : EdgeBottom);
		from[0] = dividerpos(selmon, 0, div[0]);
		from[1] = dividerpos(selmon, 1, div[1]);
	}
	ox1 = c->x;
	oy1 = c->y;
	ox2 = c->x + WIDTH(c);
	oy2 = c->y + HEIGHT(c);
	if (XGrabPointer(dpy, root, False, MOUSEMASK, GrabModeAsync, GrabModeAsync,
		None, cursor[edgecursor[edges]]->cursor, CurrentTime) != GrabSuccess)
		return;
	do {
		XMaskEvent(dpy, MOUSEMASK|ExposureMask|SubstructureRedirectMask, &ev);
		switch(ev.type) {
		case ConfigureRequest:
		case Expose:
		case MapRequest:
			handler[ev.type](&ev);
			break;
		case MotionNotify:
			if ((ev.xmotion.time - lasttime) <= (1000 / 60))
				continue;
			lasttime = ev.xmotion.time;

			if (tiled) {
				if (div[0] >= 0)
					setdivider(selmon, 0, div[0], from[0] + ev.xmotion.x - px);
				if (div[1] >= 0)
					setdivider(selmon, 1, div[1], from[1] + ev.xmotion.y - py);
				arrange(selmon);
				break;
			}
			x1 = edges & EdgeLeft ? ox1 + ev.xmotion.x - px : ox1;
			x2 = edges & EdgeRight ? ox2 + ev.xmotion.x - px : ox2;
			y1 = edges & EdgeTop ? oy1 + ev.xmotion.y - py : oy1;
			y2 = edges & EdgeBottom ? oy2 + ev.xmotion.y - py : oy2;
			bw = c->bw;
			nx = x1;
			ny = y1;
			nw = x2 - x1 - 2 * bw;
			nh = y2 - y1 - 2 * bw;

			applysizehints(c, &nx, &ny, &nw, &nh, &bw, 1);

			if (edges & EdgeLeft)
				nx = x2 - nw - 2 * bw;
			if (edges & EdgeTop)
				ny = y2 - nh - 2 * bw;
			if (nx != c->x || ny != c->y || nw != c->w || nh != c->h || bw != c->bw)
				resizeclient(c, nx, ny, nw, nh, bw);
			break;
		}
	} while (ev.type != ButtonRelease);
	XUngrabPointer(dpy, CurrentTime);
	while (XCheckMaskEvent(dpy, EnterWindowMask, &ev));
	updatehover();
	if (!c->sp && (m = recttomon(c->x, c->y, c->w, c->h)) != selmon) {
		sendmon(c, m);
		selmon = m;
		focus(NULL);
	}
}

void
resizerequest(XEvent *e)
{
	systrayresizerequest(e);
}

Client *
resizewintoclient(Window w)
{
	Client *c;
	Monitor *m;

	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next)
			if (c->resizewin && c->resizewin == w)
				return c;
	return NULL;
}

void
restack(Monitor *m)
{
	Client *c;
	XEvent ev;
	XWindowChanges wc;
	unsigned int i;

	ui_bar_draw(m);
	if (!m->sel) {
		if (m->sp)
			sprestack(m);
		return;
	}
	if (m->sel->isfloating || !LAYOUT(m)->arrange) {
		XRaiseWindow(dpy, m->sel->win);
		updateresizewin(m->sel);
	}
	wc.stack_mode = Below;
	wc.sibling = m->barwin;
	for (c = m->stack; c; c = c->snext)
		if (!c->isfloating && ISVISIBLE(c) && clientlayout(c)->arrange) {
			XConfigureWindow(dpy, c->win, CWSibling|CWStackMode, &wc);
			wc.sibling = c->win;
		}
	if (m->sp)
		sprestack(m);
	if (LAYOUT(m)->arrange == carousel)
		for (i = 0; i < LENGTH(m->peek); i++)
			carouselpeek(m, i, m->peek[i]);
	XSync(dpy, False);
	while (XCheckMaskEvent(dpy, EnterWindowMask, &ev));
	updatehover();
}

static int
pollfds(int timeout)
{
	size_t i, j, n = watches ? dynarray_length(watches) : 0;
	struct pollfd fds[n + 2];

	fds[0] = (struct pollfd){ .fd = ConnectionNumber(dpy), .events = POLLIN };
	fds[1] = (struct pollfd){ .fd = hotreload_fd(), .events = POLLIN };
	for (i = 0; i < n; i++)
		fds[i + 2] = (struct pollfd){ .fd = watches[i].fd, .events = POLLIN };
	if (poll(fds, n + 2, timeout) <= 0)
		return 0;
	for (i = 2; i < n + 2; i++)
		for (j = 0; fds[i].revents && j < dynarray_length(watches); j++)
			if (watches[j].fd == fds[i].fd) {
				watches[j].func(watches[j].fd);
				break;
			}
	return fds[1].revents & POLLIN && hotreload_saved();
}

int
run(void)
{
	XEvent ev;
	int timeout;

	/* main event loop */
	XSync(dpy, False);
	while (running && !reloading) {
		timeout = ui_bar_runupdateintervals();
		if (!XPending(dpy)) {
			if (pollfds(timeout))
				reloading = 1;
			continue;
		}
		XNextEvent(dpy, &ev);
		if (ev.type < LASTEvent && handler[ev.type])
			handler[ev.type](&ev);
	}
	reloading = 0;
	return running;
}

int
runbuttons(unsigned int click, const Arg *arg, unsigned int button, unsigned int state)
{
	unsigned int i;
	int n = 0;

	for (i = 0; i < LENGTH(buttons); i++)
		if (click == buttons[i].click && buttons[i].func && buttons[i].button == button
		&& CLEANMASK(modmask(buttons[i].mask)) == CLEANMASK(state)) {
			buttons[i].func(arg && buttons[i].arg.i == 0 ? arg : &buttons[i].arg);
			n++;
		}
	return n;
}

void
scan(void)
{
	unsigned int i, num;
	Window d1, d2, *wins = NULL;
	XWindowAttributes wa;

	if (XQueryTree(dpy, root, &d1, &d2, &wins, &num)) {
		for (i = 0; i < num; i++) {
			if (!XGetWindowAttributes(dpy, wins[i], &wa)
			|| wa.override_redirect || XGetTransientForHint(dpy, wins[i], &d1))
				continue;
			if (wa.map_state == IsViewable || getstate(wins[i]) == IconicState)
				manage(wins[i], &wa);
		}
		for (i = 0; i < num; i++) { /* now the transients */
			if (!XGetWindowAttributes(dpy, wins[i], &wa))
				continue;
			if (XGetTransientForHint(dpy, wins[i], &d1)
			&& (wa.map_state == IsViewable || getstate(wins[i]) == IconicState))
				manage(wins[i], &wa);
		}
		if (wins)
			XFree(wins);
	}
}

void
sendmon(Client *c, Monitor *m)
{
	if (c->mon == m)
		return;
	unfocus(c, 1);
	detach(c);
	detachstack(c);
	c->mon = m;
	c->sp = 0;
	c->tags = m->tagset[m->seltags]; /* assign tags of target monitor */
	attachbottom(c);
	attachstack(c);
	focus(NULL);
	arrange(NULL);
}

void
setclientstate(Client *c, long state)
{
	long data[] = { state, None };

	c->isiconic = state == IconicState;
	XChangeProperty(dpy, c->win, wmatom[WMState], wmatom[WMState], 32,
		PropModeReplace, (unsigned char *)data, 2);
}
void
setcurrentdesktop(void){
	long data[] = { 0 };
	XChangeProperty(dpy, root, netatom[NetCurrentDesktop], XA_CARDINAL, 32, PropModeReplace, (unsigned char *)data, 1);
}
void setdesktopnames(void){
	char *names[MAXTAGS];
	XTextProperty text;
	unsigned int i;

	for (i = 0; i < ntags; i++)
		names[i] = tags[i].title;
	Xutf8TextListToTextProperty(dpy, names, ntags, XUTF8StringStyle, &text);
	XSetTextProperty(dpy, root, &text, netatom[NetDesktopNames]);
	XFree(text.value);
}

int
sendevent(Window w, Atom proto, int mask, long d0, long d1, long d2, long d3, long d4)
{
	int n;
	Atom *protocols, mt;
	int exists = 0;
	XEvent ev;

	if (proto == wmatom[WMTakeFocus] || proto == wmatom[WMDelete]) {
		mt = wmatom[WMProtocols];
		if (XGetWMProtocols(dpy, w, &protocols, &n)) {
			while (!exists && n--)
				exists = protocols[n] == proto;
			XFree(protocols);
		}
	}
	else {
		exists = True;
		mt = proto;
	}

	if (exists) {
		ev.type = ClientMessage;
		ev.xclient.window = w;
		ev.xclient.message_type = mt;
		ev.xclient.format = 32;
		ev.xclient.data.l[0] = d0;
		ev.xclient.data.l[1] = d1;
		ev.xclient.data.l[2] = d2;
		ev.xclient.data.l[3] = d3;
		ev.xclient.data.l[4] = d4;
		XSendEvent(dpy, w, False, mask, &ev);
	}
	return exists;
}

void
setnumdesktops(void){
	long data[] = { ntags };
	XChangeProperty(dpy, root, netatom[NetNumberOfDesktops], XA_CARDINAL, 32, PropModeReplace, (unsigned char *)data, 1);
}

void
setrootbackground(void)
{
	int di;
	unsigned long n = 0, dl;
	unsigned char *p = NULL;
	Atom da, pmap;

	if ((pmap = XInternAtom(dpy, "_XROOTPMAP_ID", True)) != None
	&& XGetWindowProperty(dpy, root, pmap, 0L, 1L, False, XA_PIXMAP,
		&da, &di, &n, &dl, &p) == Success && p)
		XFree(p);
	if (n > 0)
		return;
	XSetWindowBackground(dpy, root, BlackPixel(dpy, screen));
	XClearWindow(dpy, root);
}

void
setup(void)
{
	int i, di;
	XSetWindowAttributes wa;
	Atom utf8string;
	struct sigaction sa;

	/* do not transform children into zombies when they terminate */
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_NOCLDSTOP | SA_NOCLDWAIT | SA_RESTART;
	sa.sa_handler = SIG_IGN;
	sigaction(SIGCHLD, &sa, NULL);

	/* clean up any zombies (inherited from .xinitrc etc) immediately */
	while (waitpid(-1, NULL, WNOHANG) > 0);

	/* init screen */
	screen = DefaultScreen(dpy);
	sw = DisplayWidth(dpy, screen);
	sh = DisplayHeight(dpy, screen);
	root = RootWindow(dpy, screen);
	xinitvisual();
	setrootbackground();
	hasshape = XShapeQueryExtension(dpy, &di, &di);

	drw = drw_create(dpy, screen, root, sw, sh, visual, depth, cmap);
	clay_layout_init(drw);

	// if (!drw_fontset_create(drw, fonts, LENGTH(fonts)))
	// 	die("no fonts could be loaded.");
	if (!ntags)
		for (i = 0; i < ndefaulttags; i++)
			addtag(defaulttags[i], defaulttags[i], NULL, NULL);
	if (!keybinds)
		setkeybinds(NULL);
	updategeom();

	/* init atoms */
	utf8string = XInternAtom(dpy, "UTF8_STRING", False);
	wmatom[WMProtocols] = XInternAtom(dpy, "WM_PROTOCOLS", False);
	wmatom[WMDelete] = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	wmatom[WMState] = XInternAtom(dpy, "WM_STATE", False);
	wmatom[WMTakeFocus] = XInternAtom(dpy, "WM_TAKE_FOCUS", False);
	wmatom[WMChangeState] = XInternAtom(dpy, "WM_CHANGE_STATE", False);
	netatom[NetActiveWindow] = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
	netatom[NetSupported] = XInternAtom(dpy, "_NET_SUPPORTED", False);
	netatom[NetSystemTray] = XInternAtom(dpy, "_NET_SYSTEM_TRAY_S0", False);
	netatom[NetSystemTrayOP] = XInternAtom(dpy, "_NET_SYSTEM_TRAY_OPCODE", False);
	netatom[NetSystemTrayOrientation] = XInternAtom(dpy, "_NET_SYSTEM_TRAY_ORIENTATION", False);
	netatom[NetSystemTrayOrientationHorz] = XInternAtom(dpy, "_NET_SYSTEM_TRAY_ORIENTATION_HORZ", False);
	netatom[NetSystemTrayVisual] = XInternAtom(dpy, "_NET_SYSTEM_TRAY_VISUAL", False);
	netatom[NetWMName] = XInternAtom(dpy, "_NET_WM_NAME", False);
	netatom[NetWMState] = XInternAtom(dpy, "_NET_WM_STATE", False);
	netatom[NetWMCheck] = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
	netatom[NetWMFullscreen] = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
	netatom[NetWMWindowType] = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
	netatom[NetWMWindowTypeDialog] = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DIALOG", False);
	netatom[NetWMWindowTypeDock] = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
	netatom[NetWMWindowTypeToolbar] = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_TOOLBAR", False);
	netatom[NetClientList] = XInternAtom(dpy, "_NET_CLIENT_LIST", False);
	netatom[NetDesktopViewport] = XInternAtom(dpy, "_NET_DESKTOP_VIEWPORT", False);
	netatom[NetNumberOfDesktops] = XInternAtom(dpy, "_NET_NUMBER_OF_DESKTOPS", False);
	netatom[NetCurrentDesktop] = XInternAtom(dpy, "_NET_CURRENT_DESKTOP", False);
	netatom[NetDesktopNames] = XInternAtom(dpy, "_NET_DESKTOP_NAMES", False);
	/* init cursors */
	cursor[CurNormal] = drw_cur_create(drw, XC_left_ptr);
	cursor[CurResizeTL] = drw_cur_create(drw, XC_top_left_corner);
	cursor[CurResizeT] = drw_cur_create(drw, XC_top_side);
	cursor[CurResizeTR] = drw_cur_create(drw, XC_top_right_corner);
	cursor[CurResizeR] = drw_cur_create(drw, XC_right_side);
	cursor[CurResizeBR] = drw_cur_create(drw, XC_bottom_right_corner);
	cursor[CurResizeB] = drw_cur_create(drw, XC_bottom_side);
	cursor[CurResizeBL] = drw_cur_create(drw, XC_bottom_left_corner);
	cursor[CurResizeL] = drw_cur_create(drw, XC_left_side);
	cursor[CurMove] = drw_cur_create(drw, XC_fleur);
	cursor[CurHand] = drw_cur_create(drw, XC_hand2);
	/* init appearance */
//  scheme = ecalloc(LENGTH(colors) + 1, sizeof(Clr *));
//  scheme[LENGTH(colors)] = drw_scm_create(drw, colors[0], alphas[0], 3);
//  for (i = 0; i < LENGTH(colors); i++)
//  scheme[i] = drw_scm_create(drw, colors[i], alphas[i], 3);
	/* init bar modules */
	ui_bar_setup();
	/* init system tray */
	setupsystray();
	/* init bars */
	updatebars();
	ui_errors_setup();
	/* supporting window for NetWMCheck */
	wmcheckwin = XCreateSimpleWindow(dpy, root, 0, 0, 1, 1, 0, 0, 0);
	XChangeProperty(dpy, wmcheckwin, netatom[NetWMCheck], XA_WINDOW, 32,
		PropModeReplace, (unsigned char *) &wmcheckwin, 1);
	XChangeProperty(dpy, wmcheckwin, netatom[NetWMName], utf8string, 8,
		PropModeReplace, (unsigned char *) "radium", 6);
	XChangeProperty(dpy, root, netatom[NetWMCheck], XA_WINDOW, 32,
		PropModeReplace, (unsigned char *) &wmcheckwin, 1);
	/* EWMH support per view */
	XChangeProperty(dpy, root, netatom[NetSupported], XA_ATOM, 32,
		PropModeReplace, (unsigned char *) netatom, NetLast);
	setnumdesktops();
	setcurrentdesktop();
	setdesktopnames();
	setviewport();
	XDeleteProperty(dpy, root, netatom[NetClientList]);
	/* select events */
	wa.cursor = cursor[CurNormal]->cursor;
	wa.event_mask = SubstructureRedirectMask|SubstructureNotifyMask
		|ButtonPressMask|PointerMotionMask|EnterWindowMask
		|LeaveWindowMask|StructureNotifyMask|PropertyChangeMask;
	XChangeWindowAttributes(dpy, root, CWEventMask|CWCursor, &wa);
	XSelectInput(dpy, root, wa.event_mask);
	grabkeys();
	updateborders();
	focus(NULL);
	compositor_enable(compositing, compositorbackend);
}

void
setviewport(void){
	long data[] = { 0, 0 };
	XChangeProperty(dpy, root, netatom[NetDesktopViewport], XA_CARDINAL, 32, PropModeReplace, (unsigned char *)data, 2);
}

static const StateStyle *
stateprop(const StateStyle *state, const StateStyle *base, unsigned int bit)
{
	return state->set & bit ? state : base->set & bit ? base : NULL;
}

static Clay_Color
pixelcolor(unsigned long pixel)
{
	float a = (pixel >> 24 & 0xff) / 255.0f, k = a > 0 ? 1 / (a * 255) : 0;

	return (Clay_Color){ (pixel >> 16 & 0xff) * k, (pixel >> 8 & 0xff) * k, (pixel & 0xff) * k, a };
}

void
setborder(Client *c, int selected)
{
	Style s = ui_styles_get((StyleSelector){ .element = ElementWindow }, NULL);
	const StateStyle *state = selected ? &s.selected : c == hovered ? &s.hover : &s.base, *p;
	unsigned long pixel = selected ? selbordercolor : c == hovered ? hoverbordercolor : normbordercolor;
	Clay_Color border = pixelcolor(pixel);
	CompositorStyle cs = { .opacity = 1 };

	if ((p = stateprop(state, &s.base, SetBorderColor))) {
		border = p->border.color;
		pixel = ui_styles_pixel(border);
	}
	XSetWindowBorder(dpy, c->win, pixel);
	c->squared = squared(c);
	if (!c->squared && (p = stateprop(state, &s.base, SetCornerRadius)))
		cs.radius = p->cornerRadius;
	if (!c->isfullscreen && (p = stateprop(state, &s.base, SetOpacity)))
		cs.opacity = p->opacity;
	if (!c->squared && (p = stateprop(state, &s.base, SetShadow)))
		cs.shadow = p->shadow;
	if (!c->squared && (p = stateprop(state, &s.base, SetOutlineWidth)) && p->outline.width > 0) {
		cs.outline.width = p->outline.width;
		cs.outline.color = (p = stateprop(state, &s.base, SetOutlineColor)) ? p->outline.color : (Clay_Color){ 0, 0, 0, 1 };
	}
	compositor_setstyle(c->win, &cs);
}

void
setfocus(Client *c)
{
	if (!c->neverfocus)
		XSetInputFocus(dpy, c->win, RevertToPointerRoot, CurrentTime);
	XChangeProperty(dpy, root, netatom[NetActiveWindow],
		XA_WINDOW, 32, PropModeReplace,
		(unsigned char *) &(c->win), 1);
	sendevent(c->win, wmatom[WMTakeFocus], NoEventMask, wmatom[WMTakeFocus], CurrentTime, 0, 0, 0);
}

void
setfullscreen(Client *c, int fullscreen)
{
	if (fullscreen && !c->isfullscreen) {
		XChangeProperty(dpy, c->win, netatom[NetWMState], XA_ATOM, 32,
			PropModeReplace, (unsigned char*)&netatom[NetWMFullscreen], 1);
		c->isfullscreen = 1;
		setborder(c, c == selmon->sel);
		c->oldstate = c->isfloating;
		c->isfloating = 1;
		resizeclient(c, c->mon->mx, c->mon->my, c->mon->mw, c->mon->mh, 0);
		XRaiseWindow(dpy, c->win);
		if (c->mon->sp)
			restack(c->mon);
	} else if (!fullscreen && c->isfullscreen){
		XChangeProperty(dpy, c->win, netatom[NetWMState], XA_ATOM, 32,
			PropModeReplace, (unsigned char*)0, 0);
		c->isfullscreen = 0;
		setborder(c, c == selmon->sel);
		c->isfloating = c->oldstate;
		c->x = c->oldx;
		c->y = c->oldy;
		c->w = c->oldw;
		c->h = c->oldh;
		c->bw = c->oldbw;
		resizeclient(c, c->x, c->y, c->w, c->h, c->bw);
		arrange(c->mon);
	}
}

void
setkeybinds(Key *list)
{
	unsigned int i;

	if (keybinds)
		dynarray_destroy(keybinds);
	if (!(keybinds = list))
		keybinds = dynarray_create(Key);
	if (!dynarray_length(keybinds))
		for (i = 0; i < ndefaultkeybinds; i++)
			dynarray_push(keybinds, defaultkeybinds[i]);
	if (mons)
		grabkeys();
}

void
setmodkey(unsigned int mask)
{
	Monitor *m;
	Client *c;

	if (mask == modkey)
		return;
	modkey = mask;
	if (!mons)
		return;
	grabkeys();
	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next)
			grabbuttons(c, c == selmon->sel);
}

void
setlayout(const Arg *arg)
{
	if (splocked(selmon))
		return;
	selmon->pertag->modes[selmon->pertag->curtag] = 0;
	selmon->mode = NULL;
	if (!arg || !arg->v || arg->v != selmon->lt[selmon->sellt]) {
		selmon->sellt = selmon->pertag->sellts[selmon->pertag->curtag] ^= 1;
		*tagdividers(selmon) = (Dividers){0};
	}
	if (arg && arg->v)
		selmon->lt[selmon->sellt] = selmon->pertag->ltidxs[selmon->pertag->curtag][selmon->sellt] = (Layout *)arg->v;
	strncpy(selmon->ltsymbol, LAYOUT(selmon)->symbol, sizeof selmon->ltsymbol);
	if (selmon->sel)
		arrange(selmon);
	else
		ui_bar_draw(selmon);
}

/* arg > 1.0 will set mfact absolutely */
void
setmfact(const Arg *arg)
{
	float f;

	if (!arg || !LAYOUT(selmon)->arrange || splocked(selmon))
		return;
	f = arg->f < 1.0 ? arg->f + selmon->mfact : arg->f - 1.0;
	if (f < 0.05 || f > 0.95)
		return;
	selmon->mfact = selmon->pertag->mfacts[selmon->pertag->curtag] = f;
	arrange(selmon);
}


void
seturgent(Client *c, int urg)
{
	XWMHints *wmh;

	c->isurgent = urg;
	if (!(wmh = XGetWMHints(dpy, c->win)))
		return;
	wmh->flags = urg ? (wmh->flags | XUrgencyHint) : (wmh->flags & ~XUrgencyHint);
	XSetWMHints(dpy, c->win, wmh);
	XFree(wmh);
}

void
showhide(Client *c)
{
	if (!c)
		return;
	if (ISVISIBLE(c)) {
		/* show clients top down */
		XMoveWindow(dpy, c->win, c->x, c->y);
		if ((!clientlayout(c)->arrange || c->isfloating) && !c->isfullscreen)
			resize(c, c->x, c->y, c->w, c->h, c->bw, 0);
		updateresizewin(c);
		showhide(c->snext);
	} else {
		/* hide clients bottom up */
		showhide(c->snext);
		XMoveWindow(dpy, c->win, WIDTH(c) * -2, c->y);
		updateresizewin(c);
	}
}

Dividers *
tagdividers(Monitor *m)
{
	return &m->pertag->dividers[m->pertag->curtag];
}

void
spawn(const Arg *arg)
{
	spawnfd(arg->v, -1);
}

pid_t
spawnfd(const char *const argv[], int fd)
{
	struct sigaction sa;
	pid_t pid = fork();

	if (pid == 0) {
		if (dpy)
			close(ConnectionNumber(dpy));
		if (fd >= 0 && fd != STDOUT_FILENO) {
			dup2(fd, STDOUT_FILENO);
			close(fd);
		}
		setsid();

		sigemptyset(&sa.sa_mask);
		sa.sa_flags = 0;
		sa.sa_handler = SIG_DFL;
		sigaction(SIGCHLD, &sa, NULL);

		execvp(argv[0], (char *const *)argv);
		die("radium: execvp '%s' failed:", argv[0]);
	}
	return pid;
}

void
tag(const Arg *arg)
{
	if (selmon->sel && arg->ui & TAGMASK && !splocked(selmon)) {
		selmon->sel->sp = 0;
		selmon->sel->tags = arg->ui & TAGMASK;
		focus(NULL);
		arrange(selmon);
	}
}

int
tagindex(const char *id)
{
	unsigned int i;

	for (i = 0; i < ntags; i++)
		if (!strcmp(tags[i].id, id))
			return i;
	return -1;
}

void
tagmon(const Arg *arg)
{
	if (!selmon->sel || !mons->next || splocked(selmon))
		return;
	sendmon(selmon->sel, dirtomon(arg->i));
}

void
togglebar(const Arg *arg)
{
	selmon->showbar = selmon->pertag->showbars[selmon->sp ? selmon->sptag : selmon->pertag->curtag] = !selmon->showbar;
	updatebarpos(selmon);
	resizebarwin(selmon);
	updatesystray(0);
	arrange(selmon);
}

void
togglefloating(const Arg *arg)
{
	if (!selmon->sel || splocked(selmon))
		return;
	if (selmon->sel->isfullscreen) /* no support for fullscreen windows */
		return;
	selmon->sel->isfloating = !selmon->sel->isfloating || selmon->sel->isfixed;
	if (selmon->sel->isfloating)
		resize(selmon->sel, selmon->sel->x, selmon->sel->y,
			selmon->sel->w - 2 * (borderwidth - selmon->sel->bw),
			selmon->sel->h - 2 * (borderwidth - selmon->sel->bw),
			borderwidth, 0);
	arrange(selmon);
}

void
togglefullscr(const Arg *arg)
{
	if(selmon->sel)
		setfullscreen(selmon->sel, !selmon->sel->isfullscreen);
}

void
togglemode(const Arg *arg)
{
	const Layout *mode = arg->v;
	unsigned int i, *active = &selmon->pertag->modes[selmon->pertag->curtag];

	if (splocked(selmon))
		return;
	if (selmon->mode == mode)
		*active &= ~(1u << (mode - modes));
	else {
		for (i = 0; i < nmodes; i++)
			if (modes[i].layer >= mode->layer)
				*active &= ~(1u << i);
		*active |= 1u << (mode - modes);
	}
	selmon->mode = topmode(*active);
	if (selmon->sel)
		arrange(selmon);
	else
		ui_bar_draw(selmon);
}

void
toggletag(const Arg *arg)
{
	unsigned int newtags;

	if (!selmon->sel || splocked(selmon))
		return;
	newtags = selmon->sel->tags ^ (arg->ui & TAGMASK);
	if (newtags) {
		selmon->sel->sp = 0;
		selmon->sel->tags = newtags;
		focus(NULL);
		arrange(selmon);
	}
	updatecurrentdesktop();
}

void
togglecreatefconly(const Arg *arg) {
	selmon->createfconly = selmon->pertag->createfconly[selmon->pertag->curtag] = !selmon->createfconly;
}

void
toggleview(const Arg *arg)
{
	unsigned int newtagset = selmon->tagset[selmon->seltags] ^ (arg->ui & TAGMASK);
	int i;

	if (newtagset) {
		closescratchpad(selmon);
		selmon->tagset[selmon->seltags] = newtagset;

		if (newtagset == ~0) {
			selmon->pertag->prevtag = selmon->pertag->curtag;
			selmon->pertag->curtag = 0;
		}

		/* test if the user did not select the same tag */
		if (!(newtagset & 1 << (selmon->pertag->curtag - 1))) {
			selmon->pertag->prevtag = selmon->pertag->curtag;
			for (i = 0; !(newtagset & 1 << i); i++) ;
			selmon->pertag->curtag = i + 1;
		}

		/* apply settings for this view */
		loadslot(selmon, selmon->pertag->curtag);

		if (selmon->showbar != selmon->pertag->showbars[selmon->pertag->curtag])
			togglebar(NULL);

		focus(NULL);
		arrange(selmon);
	}
	updatecurrentdesktop();
}

void
unfocus(Client *c, int setfocus)
{
	if (!c)
		return;
	grabbuttons(c, 0);
	setborder(c, 0);
	if (setfocus) {
		XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
		XDeleteProperty(dpy, root, netatom[NetActiveWindow]);
	}
}

unsigned int
unloadconfig(Tag *old)
{
	unsigned int n = ntags;

	memcpy(old, tags, n * sizeof(*tags));
	ntags = 0;
	unloadlayouts();
	setkeybinds(NULL);
	ui_bar_hold(1);
	ui_bar_unsetmodules();
	ui_styles_settheme(NULL, 0);
	ui_errors_hold(1);
	ui_errors_clear();
	drw_font_clear();
	unloadscratchpads();
	return n;
}

void
unmanage(Client *c, int destroyed)
{
	int i;
	unsigned int sp = c->sp;
	Monitor *m = c->mon;
	XWindowChanges wc;

	for (i = 0; i < NSLOTS; i++)
		if (c->mon->pertag->sel[i] == c)
			c->mon->pertag->sel[i] = NULL;

	detach(c);
	detachstack(c);
	if (!destroyed) {
		wc.border_width = c->oldbw;
		XGrabServer(dpy); /* avoid race conditions */
		XSetErrorHandler(xerrordummy);
		XSelectInput(dpy, c->win, NoEventMask);
		XConfigureWindow(dpy, c->win, CWBorderWidth, &wc); /* restore border */
		XUngrabButton(dpy, AnyButton, AnyModifier, c->win);
		setclientstate(c, WithdrawnState);
		XSync(dpy, False);
		XSetErrorHandler(xerror);
		XUngrabServer(dpy);
	}
	if (c->resizewin)
		XDestroyWindow(dpy, c->resizewin);
	if (c == hovered)
		hovered = NULL;
	compositor_unsetstyle(c->win);
	free(c);
	if (sp && sp == m->sp)
		spcloseempty(m);
	focus(NULL);
	updateclientlist();
	arrange(m);
}

void
unmapnotify(XEvent *e)
{
	Client *c;
	XUnmapEvent *ev = &e->xunmap;

	if (systrayunmapnotify(e))
		return;
	if ((c = wintoclient(ev->window))) {
		if (ev->send_event)
			setclientstate(c, WithdrawnState);
		else
			unmanage(c, 0);
	}
}

void
updateborders(void)
{
	Style s = ui_styles_get((StyleSelector){ .element = ElementWindow }, NULL);
	Monitor *m;
	Client *c;

	borderwidth = s.base.set & SetBorderWidth ? s.base.border.width.top : borderpx;
	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next) {
			setborder(c, c == selmon->sel);
			if (c->isfullscreen)
				c->oldbw = borderwidth;
			else if (c->bw != borderwidth) {
				c->bw = borderwidth;
				XSetWindowBorderWidth(dpy, c->win, c->bw);
				configure(c);
				updateresizewin(c);
			}
		}
}

void
updatebars(void)
{
	Monitor *m;
	XSetWindowAttributes wa = {
	.override_redirect = True,
	.background_pixel = 0,
	.border_pixel = 0,
	.colormap = cmap,
	.event_mask = ButtonPressMask|ButtonReleaseMask|ExposureMask|PointerMotionMask|EnterWindowMask|LeaveWindowMask
	};
	XClassHint ch = {"radium", "radium"};
	for (m = mons; m; m = m->next) {
		if (m->barwin)
			continue;
		m->barwin = XCreateWindow(dpy, root, m->wx, m->by, m->ww, ui_bar.dimensions.height, 0, depth,
				InputOutput, visual,
				CWOverrideRedirect|CWBackPixel|CWBorderPixel|CWColormap|CWEventMask, &wa);
		XDefineCursor(dpy, m->barwin, cursor[CurNormal]->cursor);
		raisesystray(m);
		XMapRaised(dpy, m->barwin);
		XSetClassHint(dpy, m->barwin, &ch);
		XChangeProperty(dpy, m->barwin, netatom[NetWMWindowType], XA_ATOM, 32,
			PropModeReplace, (unsigned char *)&netatom[NetWMWindowTypeDock], 1);

		// m->bardrw = drw_create(dpy, screen, m->barwin, m->ww, bh, visual, depth, cmap);
	}
}

void
updatebarpos(Monitor *m)
{
	m->wy = m->my;
	m->wh = m->mh;
	if (m->showbar) {
		m->wh -= ui_bar.dimensions.height;
		m->by = m->topbar ? m->wy : m->wy + m->wh;
		m->wy = m->topbar ? m->wy + ui_bar.dimensions.height : m->wy;
	} else
		m->by = -ui_bar.dimensions.height;
}

void
updateclientlist(void)
{
	Client *c;
	Monitor *m;

	XDeleteProperty(dpy, root, netatom[NetClientList]);
	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next)
			XChangeProperty(dpy, root, netatom[NetClientList],
				XA_WINDOW, 32, PropModeAppend,
				(unsigned char *) &(c->win), 1);
}
void updatecurrentdesktop(void){
	long rawdata[] = { selmon->tagset[selmon->seltags] };
	int i=0;
	while(*rawdata >> (i+1)){
		i++;
	}
	long data[] = { i };
	XChangeProperty(dpy, root, netatom[NetCurrentDesktop], XA_CARDINAL, 32, PropModeReplace, (unsigned char *)data, 1);
}

int
updategeom(void)
{
	int dirty = 0;

#ifdef XINERAMA
	if (XineramaIsActive(dpy)) {
		int i, j, n, nn;
		Client *c;
		Monitor *m;
		XineramaScreenInfo *info = XineramaQueryScreens(dpy, &nn);
		XineramaScreenInfo *unique = NULL;

		for (n = 0, m = mons; m; m = m->next, n++);
		/* only consider unique geometries as separate screens */
		unique = ecalloc(nn, sizeof(XineramaScreenInfo));
		for (i = 0, j = 0; i < nn; i++)
			if (isuniquegeom(unique, j, &info[i]))
				memcpy(&unique[j++], &info[i], sizeof(XineramaScreenInfo));
		XFree(info);
		nn = j;

		/* new monitors if nn > n */
		for (i = n; i < nn; i++) {
			for (m = mons; m && m->next; m = m->next);
			if (m)
				m->next = createmon();
			else
				mons = createmon();
		}
		for (i = 0, m = mons; i < nn && m; m = m->next, i++)
			if (i >= n
			|| unique[i].x_org != m->mx || unique[i].y_org != m->my
			|| unique[i].width != m->mw || unique[i].height != m->mh)
			{
				dirty = 1;
				m->num = i;
				m->mx = m->wx = unique[i].x_org;
				m->my = m->wy = unique[i].y_org;
				m->mw = m->ww = unique[i].width;
				m->mh = m->wh = unique[i].height;
				updatebarpos(m);
			}
		/* removed monitors if n > nn */
		for (i = nn; i < n; i++) {
			for (m = mons; m && m->next; m = m->next);
			closescratchpad(m);
			while ((c = m->clients)) {
				dirty = 1;
				m->clients = c->next;
				detachstack(c);
				c->mon = mons;
				attachbottom(c);
				attachstack(c);
			}
			if (m == selmon)
				selmon = mons;
			cleanupmon(m);
		}
		free(unique);
	} else
#endif /* XINERAMA */
	{ /* default monitor setup */
		if (!mons)
			mons = createmon();
		if (mons->mw != sw || mons->mh != sh) {
			dirty = 1;
			mons->mw = mons->ww = sw;
			mons->mh = mons->wh = sh;
			updatebarpos(mons);
		}
	}
	if (dirty) {
		selmon = mons;
		selmon = wintomon(root);
	}
	return dirty;
}

void
updatehover(void)
{
	Client *c = NULL, *old = hovered;
	Window r, child;
	int x, y, wx, wy;
	unsigned int mask;

	if (XQueryPointer(dpy, root, &r, &child, &x, &y, &wx, &wy, &mask) && child)
		if (!(c = wintoclient(child)) && !(c = resizewintoclient(child)))
			c = peektoclient(child);
	if (c == old)
		return;
	hovered = c;
	if (old)
		setborder(old, old == selmon->sel);
	if (c)
		setborder(c, c == selmon->sel);
}

void
updatenumlockmask(void)
{
	unsigned int i, j;
	XModifierKeymap *modmap;

	numlockmask = 0;
	modmap = XGetModifierMapping(dpy);
	for (i = 0; i < 8; i++)
		for (j = 0; j < modmap->max_keypermod; j++)
			if (modmap->modifiermap[i * modmap->max_keypermod + j]
				== XKeysymToKeycode(dpy, XK_Num_Lock))
				numlockmask = (1 << i);
	XFreeModifiermap(modmap);
}

void
updateresizewin(Client *c)
{
	int m = resizepx, t, w, h;
	XRectangle r[4];
	XWindowChanges wc;
	XSetWindowAttributes wa = {
		.override_redirect = True,
		.event_mask = ButtonPressMask|PointerMotionMask|EnterWindowMask|LeaveWindowMask,
		.cursor = cursor[CurNormal]->cursor,
	};

	if (!c->hintsvalid)
		updatesizehints(c);
	if (!hasshape || !ISVISIBLE(c) || c->isfullscreen || c->isfixed
	|| (!c->isfloating && clientlayout(c)->arrange)) {
		if (c->resizewin)
			XUnmapWindow(dpy, c->resizewin);
		return;
	}
	if (!c->resizewin)
		c->resizewin = XCreateWindow(dpy, root, 0, 0, 1, 1, 0, 0, InputOnly, CopyFromParent,
			CWOverrideRedirect|CWEventMask|CWCursor, &wa);
	t = m + c->bw;
	w = c->w + 2 * t;
	h = c->h + 2 * t;
	XMoveResizeWindow(dpy, c->resizewin, c->x - m, c->y - m, w, h);
	r[0] = (XRectangle){ 0, 0, w, t };
	r[1] = (XRectangle){ 0, h - t, w, t };
	r[2] = (XRectangle){ 0, t, t, h - 2 * t };
	r[3] = (XRectangle){ w - t, t, t, h - 2 * t };
	XShapeCombineRectangles(dpy, c->resizewin, ShapeInput, 0, 0, r, LENGTH(r), ShapeSet, Unsorted);
	wc.sibling = c->win;
	wc.stack_mode = Above;
	XConfigureWindow(dpy, c->resizewin, CWSibling|CWStackMode, &wc);
	XMapWindow(dpy, c->resizewin);
}

void
updatesizehints(Client *c)
{
	long msize;
	XSizeHints size;

	if (!XGetWMNormalHints(dpy, c->win, &size, &msize))
		/* size is uninitialized, ensure that size.flags aren't used */
		size.flags = PSize;
	if (size.flags & PBaseSize) {
		c->basew = size.base_width;
		c->baseh = size.base_height;
	} else if (size.flags & PMinSize) {
		c->basew = size.min_width;
		c->baseh = size.min_height;
	} else
		c->basew = c->baseh = 0;
	if (size.flags & PResizeInc) {
		c->incw = size.width_inc;
		c->inch = size.height_inc;
	} else
		c->incw = c->inch = 0;
	if (size.flags & PMaxSize) {
		c->maxw = size.max_width;
		c->maxh = size.max_height;
	} else
		c->maxw = c->maxh = 0;
	if (size.flags & PMinSize) {
		c->minw = size.min_width;
		c->minh = size.min_height;
	} else if (size.flags & PBaseSize) {
		c->minw = size.base_width;
		c->minh = size.base_height;
	} else
		c->minw = c->minh = 0;
	if (size.flags & PAspect) {
		c->mina = (float)size.min_aspect.y / size.min_aspect.x;
		c->maxa = (float)size.max_aspect.x / size.max_aspect.y;
	} else
		c->maxa = c->mina = 0.0;
	c->isfixed = (c->maxw && c->maxh && c->maxw == c->minw && c->maxh == c->minh);
	c->hintsvalid = 1;
}

void
updatetitle(Client *c)
{
	char *p;

	if (!gettextprop(c->win, netatom[NetWMName], c->name, sizeof c->name))
		gettextprop(c->win, XA_WM_NAME, c->name, sizeof c->name);
	if (c->name[0] == '\0') /* hack to mark broken clients */
		strcpy(c->name, broken);
	for (p = c->name; *p; p++)
		if ((unsigned char)*p < ' ')
			*p = ' ';
}

void
updatewindowtype(Client *c)
{
	Atom state = getatomprop(c, netatom[NetWMState]);
	Atom wtype = getatomprop(c, netatom[NetWMWindowType]);

	if (state == netatom[NetWMFullscreen])
		setfullscreen(c, 1);
	if (wtype == netatom[NetWMWindowTypeDialog])
		c->isfloating = 1;
}

void
updatewmhints(Client *c)
{
	XWMHints *wmh;

	if ((wmh = XGetWMHints(dpy, c->win))) {
		if (c == selmon->sel && wmh->flags & XUrgencyHint) {
			wmh->flags &= ~XUrgencyHint;
			XSetWMHints(dpy, c->win, wmh);
		} else
			c->isurgent = (wmh->flags & XUrgencyHint) ? 1 : 0;
		if (wmh->flags & InputHint)
			c->neverfocus = !wmh->input;
		else
			c->neverfocus = 0;
		XFree(wmh);
	}
}

void
view(const Arg *arg)
{
	int i;
	unsigned int tmptag;

	if (arg->ui && !(arg->ui & TAGMASK))
		return;
	if ((arg->ui & TAGMASK) == selmon->tagset[selmon->seltags]) {
		closescratchpad(selmon);
		return;
	}
	closescratchpad(selmon);
	selmon->seltags ^= 1; /* toggle sel tagset */
	if (arg->ui & TAGMASK) {
		selmon->tagset[selmon->seltags] = arg->ui & TAGMASK;
		selmon->pertag->prevtag = selmon->pertag->curtag;

		if (arg->ui == ~0)
			selmon->pertag->curtag = 0;
		else {
			for (i = 0; !(arg->ui & 1 << i); i++) ;
			selmon->pertag->curtag = i + 1;
		}
	} else {
		tmptag = selmon->pertag->prevtag;
		selmon->pertag->prevtag = selmon->pertag->curtag;
		selmon->pertag->curtag = tmptag;
	}

	loadslot(selmon, selmon->pertag->curtag);

	if (selmon->showbar != selmon->pertag->showbars[selmon->pertag->curtag])
		togglebar(NULL);

	focus(selmon->pertag->sel[selmon->pertag->curtag]);
	arrange(selmon);
	updatecurrentdesktop();
}

void
viewtag(const Arg *arg)
{
	int i;

	if (selmon && (i = tagindex(arg->v)) >= 0)
		view(&(Arg){ .ui = 1 << i });
}

void
watchfd(int fd, void (*func)(int fd))
{
	Watch w = { fd, func };

	if (!watches)
		watches = dynarray_create(Watch);
	dynarray_push(watches, w);
}

void
unwatchfd(int fd)
{
	size_t i, n = watches ? dynarray_length(watches) : 0;
	Watch last;

	for (i = 0; i < n; i++)
		if (watches[i].fd == fd) {
			dynarray_pop(watches, &last);
			if (i < n - 1)
				watches[i] = last;
			return;
		}
}

Client *
wintoclient(Window w)
{
	Client *c;
	Monitor *m;

	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next)
			if (c->win == w)
				return c;
	return NULL;
}

Monitor *
wintomon(Window w)
{
	int x, y;
	Client *c;
	Monitor *m;

	if (w == root && getrootptr(&x, &y))
		return recttomon(x, y, 1, 1);
	for (m = mons; m; m = m->next)
		if (w == m->barwin)
			return m;
	if ((c = wintoclient(w)))
		return c->mon;
	return selmon;
}

/* There's no way to check accesses to destroyed windows, thus those cases are
* ignored (especially on UnmapNotify's). Other types of errors call Xlibs
* default error handler, which may call exit. */
int
xerror(Display *dpy, XErrorEvent *ee)
{
	if (compositor_xerror(dpy, ee))
		return 0;
	if (ee->error_code == BadWindow
	|| (ee->request_code == X_SetInputFocus && ee->error_code == BadMatch)
	|| (ee->request_code == X_PolyText8 && ee->error_code == BadDrawable)
	|| (ee->request_code == X_PolyFillRectangle && ee->error_code == BadDrawable)
	|| (ee->request_code == X_PolySegment && ee->error_code == BadDrawable)
	|| (ee->request_code == X_ConfigureWindow && ee->error_code == BadMatch)
	|| (ee->request_code == X_GrabButton && ee->error_code == BadAccess)
	|| (ee->request_code == X_GrabKey && ee->error_code == BadAccess)
	|| (ee->request_code == X_CopyArea && ee->error_code == BadDrawable))
		return 0;
	fprintf(stderr, "radium: fatal error: request code=%d, error code=%d\n",
		ee->request_code, ee->error_code);
	return xerrorxlib(dpy, ee); /* may call exit */
}

int
xerrordummy(Display *dpy, XErrorEvent *ee)
{
	return 0;
}

/* Startup Error handler to check if another window manager
* is already running. */
int
xerrorstart(Display *dpy, XErrorEvent *ee)
{
	die("radium: another window manager is already running");
	return -1;
}

void
xinitvisual(void)
{
	XVisualInfo *infos;
	XRenderPictFormat *fmt;
	int nitems, i;

	XVisualInfo tpl = {
		.screen = screen,
		.depth = 32,
		.class = TrueColor
	};
	long masks = VisualScreenMask | VisualDepthMask | VisualClassMask;

	infos = XGetVisualInfo(dpy, masks, &tpl, &nitems);
	visual = NULL;
	for (i = 0; i < nitems; i++) {
		fmt = XRenderFindVisualFormat(dpy, infos[i].visual);
		if (fmt && fmt->type == PictTypeDirect && fmt->direct.alphaMask) {
			visual = infos[i].visual;
			depth = infos[i].depth;
			cmap = XCreateColormap(dpy, root, visual, AllocNone);
			break;
		}
	}
	XFree(infos);

	if (! visual) {
		visual = DefaultVisual(dpy, screen);
		depth = DefaultDepth(dpy, screen);
		cmap = DefaultColormap(dpy, screen);
	}
}

void
zoom(const Arg *arg)
{
	Client *c = selmon->sel;

	if (!LAYOUT(selmon)->arrange || !c || c->isfloating || splocked(selmon))
		return;
	if (c == nexttiled(selmon->clients) && !(c = nexttiled(c->next)))
		return;
	pop(c);
}
