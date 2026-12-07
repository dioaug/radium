/* See LICENSE file for copyright and license details. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/shape.h>
#include <pixman.h>
#ifdef XINERAMA
#include <X11/extensions/Xinerama.h>
#endif /* XINERAMA */

#include "../core.h"
#include "../ui/errors.h"
#include "../util.h"
#include "compositor.h"
#include "render.h"

#define OUTERW(W) ((W)->w + 2 * (W)->bw)
#define OUTERH(W) ((W)->h + 2 * (W)->bw)
#define MAXAGE 6

typedef struct Win Win;
struct Win {
	Window id;
	int x, y, w, h, bw;
	int depth;
	int inputonly;
	int mapped;
	int damaged;
	int shaped;
	int nrects;
	XRectangle *rects;
	Damage damage;
	Pixmap pixmap;
	Texture texture;
	int styled;
	CompositorStyle style;
	int unredirect, unredirected;
	Win *next;
};

typedef struct {
	Window w;
	CompositorStyle s;
} WinStyle;

static Display *display;
static int screen, sw, sh;
static Window root, overlay, owner;
static int damageevent, shapeevent;
static int redirected, dirty, xerrorcode;
static Atom rootpmaps[2];
static Texture background;
static int bgw, bgh;
static Win *wins;
static XRectangle *monitors;
static int nmonitors;
static Region shape;
static pixman_region32_t damage, frames[MAXAGE];
static char failure[256];

static pthread_t thread;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t started = PTHREAD_COND_INITIALIZER;
static int wake[2] = { -1, -1 };
static int running, stopping, status, backend;
static WinStyle *styles;
static size_t nstyles, capstyles;

static void
poke(void)
{
	if (running && write(wake[1], "", 1) < 0 && errno != EAGAIN)
		perror("radium: compositor");
}

static int
visible(Win *w)
{
	return w->mapped && !w->inputonly && (!w->shaped || w->nrects)
		&& w->x < sw && w->y < sh && w->x + OUTERW(w) > 0 && w->y + OUTERH(w) > 0;
}

static void
damagerect(int x, int y, int w, int h)
{
	int x1 = MIN(x + w, sw), y1 = MIN(y + h, sh);

	x = MAX(x, 0);
	y = MAX(y, 0);
	if (x < x1 && y < y1) {
		pixman_region32_union_rect(&damage, &damage, x, y, x1 - x, y1 - y);
		dirty = 1;
	}
}

static void
damageall(void)
{
	damagerect(0, 0, sw, sh);
}

static void
extents(Win *w, int e[4])
{
	if (w->styled)
		render_extents(w->x, w->y, OUTERW(w), OUTERH(w), &w->style, e);
	else {
		e[0] = w->x;
		e[1] = w->y;
		e[2] = OUTERW(w);
		e[3] = OUTERH(w);
	}
}

static void
damagewin(Win *w)
{
	int e[4];

	if (!visible(w) || w->unredirected)
		return;
	extents(w, e);
	damagerect(e[0], e[1], e[2], e[3]);
}

static void
resetframes(void)
{
	int i;

	for (i = 0; i < MAXAGE; i++) {
		pixman_region32_fini(&frames[i]);
		pixman_region32_init_rect(&frames[i], 0, 0, sw, sh);
	}
}

static Win *
find(Window id)
{
	Win *w;

	for (w = wins; w && w->id != id; w = w->next);
	return w;
}

static void
detachwin(Win *w)
{
	Win **p;

	for (p = &wins; *p && *p != w; p = &(*p)->next);
	if (*p)
		*p = w->next;
	w->next = NULL;
}

static void
totop(Win *w)
{
	Win **p;

	detachwin(w);
	for (p = &wins; *p; p = &(*p)->next);
	*p = w;
}

static void
stack(Win *w, Window above)
{
	Win *a = above ? find(above) : NULL;

	if (above && !a) {
		totop(w);
		return;
	}
	detachwin(w);
	if (a) {
		w->next = a->next;
		a->next = w;
	} else {
		w->next = wins;
		wins = w;
	}
}

static void
getshape(Win *w)
{
	int bshaped, cshaped, xb, yb, xc, yc, ordering;
	unsigned int wb, hb, wc, hc;

	if (w->rects)
		XFree(w->rects);
	w->rects = NULL;
	w->nrects = 0;
	w->shaped = XShapeQueryExtents(display, w->id, &bshaped, &xb, &yb, &wb, &hb, &cshaped, &xc, &yc, &wc, &hc)
		&& bshaped;
	if (w->shaped && !(w->rects = XShapeGetRectangles(display, w->id, ShapeBounding, &w->nrects, &ordering)))
		w->nrects = 0;
}

static int
decorated(Win *w)
{
	const CompositorStyle *s = &w->style;
	const Clay_CornerRadius *r = &s->radius;

	return w->styled && (s->opacity < 1 || r->topLeft > 0 || r->topRight > 0 || r->bottomRight > 0 || r->bottomLeft > 0
		|| s->shadow.color.a > 0 || (s->outline.width > 0 && s->outline.color.a > 0));
}

static int
rectangular(Win *w)
{
	const XRectangle *r = w->rects;

	return !w->shaped || (w->nrects == 1 && r->x <= -w->bw && r->y <= -w->bw
		&& r->x + r->width >= w->w + w->bw && r->y + r->height >= w->h + w->bw);
}

static int
coversmonitor(Win *w)
{
	int i;

	for (i = 0; i < nmonitors; i++)
		if (w->x <= monitors[i].x && w->y <= monitors[i].y && w->x + OUTERW(w) >= monitors[i].x + monitors[i].width
		&& w->y + OUTERH(w) >= monitors[i].y + monitors[i].height)
			return 1;
	return 0;
}

static int
overlaps(Win *a, Win *b)
{
	return a->x < b->x + OUTERW(b) && b->x < a->x + OUTERW(a) && a->y < b->y + OUTERH(b) && b->y < a->y + OUTERH(a);
}

static int
unredirectable(Win *w)
{
	Win *a;

	if (!visible(w) || w->depth == 32 || !rectangular(w) || decorated(w) || !coversmonitor(w))
		return 0;
	for (a = w->next; a; a = a->next)
		if (visible(a) && overlaps(a, w))
			return 0;
	return 1;
}

static void
updatemonitors(void)
{
#ifdef XINERAMA
	XineramaScreenInfo *info;
	int i, n;
#endif /* XINERAMA */

	free(monitors);
	monitors = NULL;
	nmonitors = 0;
#ifdef XINERAMA
	if (XineramaIsActive(display) && (info = XineramaQueryScreens(display, &n))) {
		if (n > 0) {
			monitors = ecalloc(n, sizeof(*monitors));
			for (i = 0; i < n; i++)
				monitors[i] = (XRectangle){ info[i].x_org, info[i].y_org, info[i].width, info[i].height };
			nmonitors = n;
		}
		XFree(info);
	}
#endif /* XINERAMA */
	if (!nmonitors) {
		monitors = ecalloc(1, sizeof(*monitors));
		monitors[0] = (XRectangle){ 0, 0, sw, sh };
		nmonitors = 1;
	}
}

static void
release(Win *w)
{
	if (!w->pixmap)
		return;
	render_unbind(&w->texture);
	XFreePixmap(display, w->pixmap);
	w->pixmap = None;
}

static int
bindwin(Win *w)
{
	XWindowAttributes wa;
	int was = visible(w), e[4];

	extents(w, e);
	XGrabServer(display);
	if (XGetWindowAttributes(display, w->id, &wa) && wa.map_state == IsViewable) {
		w->pixmap = XCompositeNameWindowPixmap(display, w->id);
		w->x = wa.x;
		w->y = wa.y;
		w->w = wa.width;
		w->h = wa.height;
		w->bw = wa.border_width;
	}
	XUngrabServer(display);
	if (!w->pixmap)
		return 0;
	if (!render_bind(&w->texture, w->pixmap, w->depth)) {
		XFreePixmap(display, w->pixmap);
		w->pixmap = None;
		return 0;
	}
	w->damaged = 0;
	if (was)
		damagerect(e[0], e[1], e[2], e[3]);
	damagewin(w);
	return 1;
}

static Win *
add(Window id)
{
	XWindowAttributes wa;
	Win *w;

	if (id == overlay || id == owner || find(id) || !XGetWindowAttributes(display, id, &wa))
		return NULL;
	w = ecalloc(1, sizeof(*w));
	w->id = id;
	w->x = wa.x;
	w->y = wa.y;
	w->w = wa.width;
	w->h = wa.height;
	w->bw = wa.border_width;
	w->depth = wa.depth;
	w->inputonly = wa.class == InputOnly;
	w->mapped = wa.map_state == IsViewable;
	if (!w->inputonly) {
		w->damage = XDamageCreate(display, id, XDamageReportBoundingBox);
		XShapeSelectInput(display, id, ShapeNotifyMask);
		getshape(w);
	}
	totop(w);
	return w;
}

static void
removewin(Win *w, int destroyed)
{
	release(w);
	if (w->damage && !destroyed)
		XDamageDestroy(display, w->damage);
	if (w->rects)
		XFree(w->rects);
	detachwin(w);
	free(w);
}

static void
unredirectfullscreen(void)
{
	XRectangle r = { 0, 0, sw, sh };
	Region region = XCreateRegion(), cut = XCreateRegion();
	Win *w;

	for (w = wins; w; w = w->next)
		if ((w->unredirect = unredirectable(w)) && !w->unredirected) {
			XCompositeUnredirectWindow(display, w->id, CompositeRedirectManual);
			release(w);
			if (w->damage)
				XDamageDestroy(display, w->damage);
			w->damage = None;
			w->unredirected = 1;
		}
	XUnionRectWithRegion(&r, region, region);
	for (w = wins; w; w = w->next)
		if (w->unredirect) {
			r = (XRectangle){ w->x, w->y, OUTERW(w), OUTERH(w) };
			XUnionRectWithRegion(&r, cut, cut);
		}
	XSubtractRegion(region, cut, region);
	XDestroyRegion(cut);
	if (XEqualRegion(region, shape))
		XDestroyRegion(region);
	else {
		XShapeCombineRegion(display, overlay, ShapeBounding, 0, 0, region, ShapeSet);
		XDestroyRegion(shape);
		shape = region;
		damageall();
	}
	for (w = wins; w; w = w->next)
		if (!w->unredirect && w->unredirected) {
			XCompositeRedirectWindow(display, w->id, CompositeRedirectManual);
			w->damage = XDamageCreate(display, w->id, XDamageReportBoundingBox);
			w->unredirected = 0;
		}
}

static void
updatebackground(void)
{
	Atom type;
	Window r;
	Pixmap p = None;
	int format, x, y;
	unsigned int w, h, bw, depth;
	unsigned long n, after;
	unsigned char *data;
	size_t i;

	for (i = 0; i < LENGTH(rootpmaps) && !p; i++) {
		data = NULL;
		if (XGetWindowProperty(display, root, rootpmaps[i], 0, 1, False, XA_PIXMAP, &type, &format, &n, &after,
			&data) == Success && data && type == XA_PIXMAP && format == 32 && n == 1)
			p = *(Pixmap *)data;
		if (data)
			XFree(data);
	}
	render_unbind(&background);
	if (p && XGetGeometry(display, p, &r, &x, &y, &w, &h, &bw, &depth) && render_bind(&background, p, depth)) {
		bgw = w;
		bgh = h;
	}
}

static void
reconfigure(XConfigureEvent *ev)
{
	Win *w;

	if (ev->window == root) {
		sw = ev->width;
		sh = ev->height;
		XResizeWindow(display, overlay, sw, sh);
		updatemonitors();
		resetframes();
		damageall();
		return;
	}
	if (!(w = find(ev->window)))
		return;
	damagewin(w);
	if (w->w != ev->width || w->h != ev->height || w->bw != ev->border_width)
		release(w);
	w->x = ev->x;
	w->y = ev->y;
	w->w = ev->width;
	w->h = ev->height;
	w->bw = ev->border_width;
	stack(w, ev->above);
	damagewin(w);
}

static void
handle(XEvent *ev)
{
	XDamageNotifyEvent *de = (XDamageNotifyEvent *)ev;
	Win *w;

	if (ev->type == damageevent + XDamageNotify) {
		XDamageSubtract(display, de->damage, None, None);
		if ((w = find(de->drawable))) {
			w->damaged = 1;
			if (visible(w) && !w->unredirected)
				damagerect(w->x + w->bw + de->area.x, w->y + w->bw + de->area.y, de->area.width, de->area.height);
		}
		return;
	}
	if (ev->type == shapeevent + ShapeNotify) {
		if (((XShapeEvent *)ev)->kind == ShapeBounding && (w = find(((XShapeEvent *)ev)->window))) {
			damagewin(w);
			getshape(w);
			damagewin(w);
		}
		return;
	}
	switch (ev->type) {
	case CreateNotify:
		add(ev->xcreatewindow.window);
		break;
	case ConfigureNotify:
		reconfigure(&ev->xconfigure);
		break;
	case MapNotify:
		if ((w = find(ev->xmap.window)) || (w = add(ev->xmap.window))) {
			w->mapped = 1;
			release(w);
			damagewin(w);
		}
		break;
	case UnmapNotify:
		if ((w = find(ev->xunmap.window))) {
			damagewin(w);
			w->mapped = 0;
			release(w);
		}
		break;
	case DestroyNotify:
		if ((w = find(ev->xdestroywindow.window))) {
			damagewin(w);
			removewin(w, 1);
		}
		break;
	case ReparentNotify:
		if (ev->xreparent.parent == root) {
			if ((w = add(ev->xreparent.window)))
				damagewin(w);
		} else if ((w = find(ev->xreparent.window))) {
			damagewin(w);
			removewin(w, 0);
		}
		break;
	case CirculateNotify:
		if ((w = find(ev->xcirculate.window))) {
			if (ev->xcirculate.place == PlaceOnBottom)
				stack(w, None);
			else
				totop(w);
			damagewin(w);
		}
		break;
	case GravityNotify:
		if ((w = find(ev->xgravity.window))) {
			damagewin(w);
			w->x = ev->xgravity.x;
			w->y = ev->xgravity.y;
			damagewin(w);
		}
		break;
	case PropertyNotify:
		if (ev->xproperty.window == root
		&& (ev->xproperty.atom == rootpmaps[0] || ev->xproperty.atom == rootpmaps[1])) {
			updatebackground();
			damageall();
		}
		break;
	case Expose:
		if (ev->xexpose.window == overlay)
			damagerect(ev->xexpose.x, ev->xexpose.y, ev->xexpose.width, ev->xexpose.height);
		break;
	}
}

static void
syncstyles(void)
{
	CompositorStyle s;
	Win *w;
	size_t i;
	int styled;

	pthread_mutex_lock(&lock);
	for (w = wins; w; w = w->next) {
		for (i = 0; i < nstyles && styles[i].w != w->id; i++);
		styled = i < nstyles;
		s = styled ? styles[i].s : w->style;
		if (styled == w->styled && !memcmp(&s, &w->style, sizeof(s)))
			continue;
		damagewin(w);
		w->styled = styled;
		w->style = s;
		damagewin(w);
	}
	pthread_mutex_unlock(&lock);
}

static int
intersects(const int e[4], const pixman_box32_t *b)
{
	return e[0] < b->x2 && b->x1 < e[0] + e[2] && e[1] < b->y2 && b->y1 < e[1] + e[3];
}

static void
draw(const pixman_box32_t *b)
{
	static const CompositorStyle plain = { .opacity = 1 };
	int e[4] = { 0, 0, bgw, bgh };
	Win *w;

	render_clip(b->x1, b->y1, b->x2 - b->x1, b->y2 - b->y1);
	if (background.glx && intersects(e, b))
		render_window(&background, 0, 0, bgw, bgh, NULL, 0, 0, &plain);
	for (w = wins; w; w = w->next) {
		if (!visible(w) || w->unredirected || !w->pixmap)
			continue;
		extents(w, e);
		if (!intersects(e, b))
			continue;
		if (w->styled && w->style.shadow.color.a > 0)
			render_shadow(w->x, w->y, OUTERW(w), OUTERH(w), &w->style);
		render_window(&w->texture, w->x, w->y, OUTERW(w), OUTERH(w), w->shaped ? w->rects : NULL, w->nrects, w->bw,
			w->styled ? &w->style : &plain);
		if (w->styled)
			render_outline(w->x, w->y, OUTERW(w), OUTERH(w), &w->style);
	}
}

static void
paint(void)
{
	pixman_region32_t region;
	pixman_box32_t *boxes;
	Win *w;
	int i, n, age;

	syncstyles();
	unredirectfullscreen();
	for (w = wins; w; w = w->next)
		if (visible(w) && !w->unredirected && !w->pixmap)
			bindwin(w);
	dirty = 0;
	if (XEmptyRegion(shape) || !pixman_region32_not_empty(&damage)) {
		pixman_region32_clear(&damage);
		return;
	}
	for (w = wins; w; w = w->next)
		if (w->damaged && w->pixmap && visible(w) && !w->unredirected) {
			render_rebind(&w->texture);
			w->damaged = 0;
		}
	pixman_region32_init(&region);
	pixman_region32_copy(&region, &damage);
	age = render_age();
	if (age < 1 || age > MAXAGE)
		pixman_region32_union_rect(&region, &region, 0, 0, sw, sh);
	else
		for (i = 0; i < age - 1; i++)
			pixman_region32_union(&region, &region, &frames[i]);
	pixman_region32_intersect_rect(&region, &region, 0, 0, sw, sh);
	pixman_region32_fini(&frames[MAXAGE - 1]);
	memmove(&frames[1], &frames[0], (MAXAGE - 1) * sizeof(*frames));
	frames[0] = damage;
	pixman_region32_init(&damage);
	render_begin(sw, sh);
	boxes = pixman_region32_rectangles(&region, &n);
	for (i = 0; i < n; i++)
		draw(&boxes[i]);
	render_end();
	pixman_region32_fini(&region);
}

static int
initialize(void)
{
	Window r, parent, *children = NULL;
	unsigned int i, n;
	int event, error, major = 0, minor = 0;
	char name[32];
	Atom cm;

	screen = DefaultScreen(display);
	root = RootWindow(display, screen);
	sw = DisplayWidth(display, screen);
	sh = DisplayHeight(display, screen);
	pixman_region32_init(&damage);
	for (i = 0; i < MAXAGE; i++)
		pixman_region32_init(&frames[i]);
	if (!XCompositeQueryExtension(display, &event, &error) || !XCompositeQueryVersion(display, &major, &minor)
	|| (major == 0 && minor < 3)) {
		snprintf(failure, sizeof failure, "the X server has no Composite extension 0.3");
		return 0;
	}
	if (!XDamageQueryExtension(display, &damageevent, &error)) {
		snprintf(failure, sizeof failure, "the X server has no Damage extension");
		return 0;
	}
	if (!XShapeQueryExtension(display, &shapeevent, &error)) {
		snprintf(failure, sizeof failure, "the X server has no Shape extension");
		return 0;
	}
	snprintf(name, sizeof name, "_NET_WM_CM_S%d", screen);
	cm = XInternAtom(display, name, False);
	rootpmaps[0] = XInternAtom(display, "_XROOTPMAP_ID", False);
	rootpmaps[1] = XInternAtom(display, "ESETROOT_PMAP_ID", False);
	if (XGetSelectionOwner(display, cm) != None) {
		snprintf(failure, sizeof failure, "another compositor is running");
		return 0;
	}
	XGrabServer(display);
	xerrorcode = 0;
	XCompositeRedirectSubwindows(display, root, CompositeRedirectManual);
	XSync(display, False);
	if (xerrorcode) {
		XUngrabServer(display);
		snprintf(failure, sizeof failure, "another compositor is running");
		return 0;
	}
	redirected = 1;
	XSelectInput(display, root, SubstructureNotifyMask | StructureNotifyMask | PropertyChangeMask);
	owner = XCreateWindow(display, root, -1, -1, 1, 1, 0, 0, InputOnly, CopyFromParent, 0, NULL);
	overlay = XCompositeGetOverlayWindow(display, root);
	XShapeCombineMask(display, overlay, ShapeBounding, 0, 0, None, ShapeSet);
	XShapeCombineRectangles(display, overlay, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);
	shape = XCreateRegion();
	XUnionRectWithRegion(&(XRectangle){ 0, 0, sw, sh }, shape, shape);
	updatemonitors();
	XSelectInput(display, overlay, ExposureMask);
	if (XQueryTree(display, root, &r, &parent, &children, &n)) {
		for (i = 0; i < n; i++)
			add(children[i]);
		if (children)
			XFree(children);
	}
	XUngrabServer(display);
	XSetSelectionOwner(display, cm, owner, CurrentTime);
	if (!render_init(display, screen, overlay, backend, failure, sizeof failure))
		return 0;
	updatebackground();
	resetframes();
	damageall();
	return 1;
}

static void
teardown(void)
{
	int i;

	while (wins)
		removewin(wins, 0);
	render_unbind(&background);
	render_cleanup();
	if (overlay) {
		XShapeCombineMask(display, overlay, ShapeBounding, 0, 0, None, ShapeSet);
		XCompositeReleaseOverlayWindow(display, root);
	}
	if (shape)
		XDestroyRegion(shape);
	pixman_region32_fini(&damage);
	pixman_region32_init(&damage);
	for (i = 0; i < MAXAGE; i++) {
		pixman_region32_fini(&frames[i]);
		pixman_region32_init(&frames[i]);
	}
	free(monitors);
	shape = NULL;
	monitors = NULL;
	nmonitors = 0;
	if (redirected)
		XCompositeUnredirectSubwindows(display, root, CompositeRedirectManual);
	if (owner)
		XDestroyWindow(display, owner);
	XSync(display, False);
	overlay = owner = None;
	redirected = 0;
}

static int
stopped(void)
{
	int s;

	pthread_mutex_lock(&lock);
	s = stopping;
	pthread_mutex_unlock(&lock);
	return s;
}

static void *
loop(void *arg)
{
	struct pollfd pfd[2];
	XEvent ev;
	char buf[64];
	int ok = initialize();

	pthread_mutex_lock(&lock);
	status = ok ? 1 : -1;
	pthread_cond_signal(&started);
	pthread_mutex_unlock(&lock);
	pfd[0] = (struct pollfd){ .fd = ConnectionNumber(display), .events = POLLIN };
	pfd[1] = (struct pollfd){ .fd = wake[0], .events = POLLIN };
	while (ok) {
		while (XPending(display)) {
			XNextEvent(display, &ev);
			handle(&ev);
		}
		if (stopped())
			break;
		if (dirty) {
			dirty = 0;
			paint();
			continue;
		}
		if (poll(pfd, LENGTH(pfd), -1) > 0 && pfd[1].revents & POLLIN) {
			while (read(wake[0], buf, sizeof buf) > 0);
			dirty = 1;
		}
	}
	teardown();
	return NULL;
}

static int
openwake(void)
{
	int i;

	if (wake[0] >= 0)
		return 1;
	if (pipe(wake) < 0)
		return 0;
	for (i = 0; i < 2; i++) {
		fcntl(wake[i], F_SETFD, FD_CLOEXEC);
		fcntl(wake[i], F_SETFL, O_NONBLOCK);
	}
	return 1;
}

static void
start(void)
{
	if (!openwake()) {
		ui_errors_add(NULL, "Cannot start the compositor: %s", strerror(errno));
		return;
	}
	if (!(display = XOpenDisplay(DisplayString(dpy)))) {
		ui_errors_add(NULL, "Cannot start the compositor, it can't open the display");
		return;
	}
	stopping = 0;
	status = 0;
	if (pthread_create(&thread, NULL, loop, NULL)) {
		XCloseDisplay(display);
		display = NULL;
		ui_errors_add(NULL, "Cannot start the compositor, it can't create its thread");
		return;
	}
	pthread_mutex_lock(&lock);
	while (!status)
		pthread_cond_wait(&started, &lock);
	pthread_mutex_unlock(&lock);
	if (status > 0) {
		running = 1;
		return;
	}
	pthread_join(thread, NULL);
	XCloseDisplay(display);
	display = NULL;
	ui_errors_add(NULL, "Cannot start the compositor, %s", failure);
}

static void
stop(void)
{
	pthread_mutex_lock(&lock);
	stopping = 1;
	pthread_mutex_unlock(&lock);
	poke();
	pthread_join(thread, NULL);
	XCloseDisplay(display);
	display = NULL;
	running = 0;
}

void
compositor_cleanup(void)
{
	size_t i;

	if (running)
		stop();
	for (i = 0; i < LENGTH(wake); i++)
		if (wake[i] >= 0)
			close(wake[i]);
	wake[0] = wake[1] = -1;
	free(styles);
	styles = NULL;
	nstyles = capstyles = 0;
}

void
compositor_enable(int enable, int b)
{
	if (running && (!enable || b != backend))
		stop();
	if (enable && !running) {
		backend = b;
		start();
	}
}

void
compositor_setstyle(Window w, const CompositorStyle *s)
{
	size_t i;
	int changed;

	pthread_mutex_lock(&lock);
	for (i = 0; i < nstyles && styles[i].w != w; i++);
	if (i == nstyles) {
		if (nstyles == capstyles) {
			capstyles = capstyles ? capstyles * 2 : 16;
			if (!(styles = realloc(styles, capstyles * sizeof(*styles))))
				die("realloc:");
		}
		styles[nstyles++].w = w;
		changed = 1;
	} else
		changed = memcmp(&styles[i].s, s, sizeof(*s));
	styles[i].s = *s;
	pthread_mutex_unlock(&lock);
	if (changed)
		poke();
}

void
compositor_unsetstyle(Window w)
{
	size_t i;

	pthread_mutex_lock(&lock);
	for (i = 0; i < nstyles && styles[i].w != w; i++);
	if (i < nstyles)
		styles[i] = styles[--nstyles];
	pthread_mutex_unlock(&lock);
}

int
compositor_xerror(Display *d, XErrorEvent *ee)
{
	if (!display || d != display)
		return 0;
	xerrorcode = ee->error_code;
	return 1;
}
