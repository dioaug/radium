/* See LICENSE file for copyright and license details. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "layouts.h"
#include "../lib/dynarray/dynarray.h"

const Layout *defaultlayout = &layouts[0];
static Layout *customlayouts, *oldlayouts;

static void
freelayouts(Layout *list)
{
	size_t i;

	if (!list)
		return;
	for (i = 0; i < dynarray_length(list); i++) {
		free((char *)list[i].id);
		free((char *)list[i].name);
		free((char *)list[i].symbol);
	}
	dynarray_destroy(list);
}

int
addlayout(const char *id, const char *name, const char *symbol, void (*arrange)(Monitor *))
{
	if (getlayout(id))
		return 0;
	if (!customlayouts)
		customlayouts = dynarray_create(Layout);
	dynarray_push_rval(customlayouts, ((Layout){ estrdup(id), estrdup(name), estrdup(symbol), arrange }));
	return 1;
}

void
carouselpeek(Monitor *m, int i, Client *c)
{
	XSetWindowAttributes wa = {
		.override_redirect = True,
		.event_mask = ButtonPressMask|EnterWindowMask|LeaveWindowMask,
		.cursor = cursor[CurHand]->cursor,
	};
	XWindowChanges wc = { .stack_mode = Above };
	int x1 = 0, x2 = 0;

	if (c) {
		x1 = MAX(c->x, m->wx);
		x2 = MIN(c->x + WIDTH(c), m->wx + m->ww);
	}
	if (x2 <= x1) {
		if (m->peek[i])
			XUnmapWindow(dpy, m->peekwin[i]);
		m->peek[i] = NULL;
		return;
	}
	if (!m->peekwin[i])
		m->peekwin[i] = XCreateWindow(dpy, DefaultRootWindow(dpy), 0, 0, 1, 1, 0, 0, InputOnly, CopyFromParent,
			CWOverrideRedirect|CWEventMask|CWCursor, &wa);
	m->peek[i] = c;
	XMoveResizeWindow(dpy, m->peekwin[i], x1, c->y, x2 - x1, HEIGHT(c));
	wc.sibling = c->win;
	XConfigureWindow(dpy, m->peekwin[i], CWSibling|CWStackMode, &wc);
	XMapWindow(dpy, m->peekwin[i]);
}

void
carouselsides(Client *c, Client **l, Client **r)
{
	Client *p;

	*l = NULL;
	for (p = nexttiled(c->mon->clients); p && p != c; p = nexttiled(p->next))
		*l = p;
	*r = nexttiled(c->next);
}

void
clearlayouts(void)
{
	freelayouts(customlayouts);
	customlayouts = NULL;
}

void
freeoldlayouts(void)
{
	freelayouts(oldlayouts);
	oldlayouts = NULL;
}

const Layout *
getlayout(const char *id)
{
	size_t i;

	if (!id)
		return NULL;
	for (i = 0; i < nlayouts; i++)
		if (!strcmp(layouts[i].id, id))
			return &layouts[i];
	for (i = 0; customlayouts && i < dynarray_length(customlayouts); i++)
		if (!strcmp(customlayouts[i].id, id))
			return &customlayouts[i];
	return NULL;
}

const Layout *
getmode(const char *id)
{
	unsigned int i;

	for (i = 0; id && i < nmodes; i++)
		if (!strcmp(modes[i].id, id))
			return &modes[i];
	return NULL;
}

Client *
peektoclient(Window w)
{
	Monitor *m;
	unsigned int i;

	for (m = mons; m; m = m->next)
		for (i = 0; i < LENGTH(m->peekwin); i++)
			if (m->peek[i] && m->peekwin[i] == w)
				return m->peek[i];
	return NULL;
}

const Layout *
relayout(const Layout *l, unsigned int i)
{
	const Layout *r = getlayout(l->id);

	return r ? r : taglayout(i);
}

void
resizetiled(Client *c, int x, int y, int w, int h)
{
	Monitor *m = c->mon;
	int bw = borderpx, gap = gappx;
	int l = x == m->wx ? gap : gap / 2;
	int t = y == m->wy ? gap : gap / 2;
	int r = x + w == m->wx + m->ww ? gap : gap / 2;
	int b = y + h == m->wy + m->wh ? gap : gap / 2;

	resize(c, x + l, y + t, w - 2 * bw - l - r, h - 2 * bw - t - b, bw, 0);
}

const Layout *
taglayout(unsigned int i)
{
	const Layout *l = i && i <= ntags ? getlayout(tags[i - 1].layout) : NULL;

	return l ? l : defaultlayout;
}

const Layout *
topmode(unsigned int active)
{
	const Layout *top = NULL;
	unsigned int i;

	for (i = 0; i < nmodes; i++)
		if (active & 1u << i && (!top || modes[i].layer > top->layer))
			top = &modes[i];
	return top;
}

void
unloadlayouts(void)
{
	oldlayouts = customlayouts;
	customlayouts = NULL;
	defaultlayout = &layouts[0];
}

void
maximized(Monitor *m)
{
	unsigned int n = 0;
	Client *c;

	for (c = m->clients; c; c = c->next)
		if (ISVISIBLE(c))
			n++;
	if (n > 0) /* override layout symbol */
		snprintf(m->ltsymbol, sizeof m->ltsymbol, " %d", n);
	for (c = m->stack; c && (!ISVISIBLE(c) || c->isfloating); c = c->snext)
	;
		if (c && !c->isfloating) {
			XMoveWindow(dpy, c->win, m->wx, m->wy);
				resize(c, m->wx, m->wy, m->ww, m->wh, 0, 0);
			c = c->snext;
		}
		for (; c; c = c->snext)
			if (!c->isfloating && ISVISIBLE(c))
				XMoveWindow(dpy, c->win, WIDTH(c) * -2, c->y);
}

static void
fibonacci(Monitor *m, int s) {
	unsigned int i, n, nx, ny, nw, nh;

	Client *c;
	for(n = 0, c = nexttiled(m->clients); c; c = nexttiled(c->next), n++);
	if(n == 0)
		return;

	nx = m->wx;
	ny = m->wy;
	nw = m->ww;
	nh = m->wh;

	for(i = 0, c = nexttiled(m->clients); c; c = nexttiled(c->next)) {
		if((i % 2 && nh / 2 > 2 * c->bw)
			|| (!(i % 2) && nw / 2 > 2 * c->bw)) {
			if(i < n - 1) {
				if(i % 2) nh /= 2;
				else       nw /= 2;

				if((i % 4) == 2 && !s)      nx += nw;
				else if((i % 4) == 3 && !s) ny += nh;
			}
			if((i % 4) == 0) {
				if(s)      ny += nh;
				else       ny -= nh;
			}
			else if((i % 4) == 1) nx += nw;
			else if((i % 4) == 2) ny += nh;
			else if((i % 4) == 3) {
				if(s)      nx += nw;
				else       nx -= nw;
			}

			if(i == 0) {
				if(n != 1)
					nw = m->ww * m->mfact;
				ny = m->wy;
			}
			else if(i == 1) {
				nw = m->ww - nw;
			}
			i++;
		}

		resizetiled(c, nx, ny, nw, nh);
	}
}

void
spiral(Monitor *m) {
	fibonacci(m, 0);
}

static void
carouselplace(Client *c, int x, int y, int w, int h)
{
	XMoveWindow(dpy, c->win, x, y);
	resize(c, x, y, w - 2 * borderpx, h - 2 * borderpx, borderpx, 0);
}

void
carousel(Monitor *m)
{
	Client *c, *sel, *l = NULL, *r = NULL;
	Monitor *o;
	int gap = gappx, space = MAX(carouselgap, gappx);
	int cw = MIN((int)(m->ww * carouselfact), (m->wh - 2 * gap) * 16 / 9), ch = cw * 9 / 16;
	int sw = cw * carouselscale, sh = ch * carouselscale;
	int cx = m->wx + (m->ww - cw) / 2, cy = m->wy + (m->wh - ch) / 2, sy = cy + (ch - sh) / 2;
	int lx = cx - space - sw, lw = sw, rx = cx + cw + space, rw = sw;

	for (sel = m->stack; sel && (!ISVISIBLE(sel) || sel->isfloating); sel = sel->snext);
	if (sel)
		carouselsides(sel, &l, &r);
	if (cx - space - gap <= m->wx)
		l = r = NULL;
	for (o = mons; o; o = o->next) {
		if (o == m)
			continue;
		if (INTERSECT(lx, sy, m->wx - lx, sh, o) > 0) {
			lx = m->wx + gap;
			lw = cx - space - lx;
		}
		if (INTERSECT(m->wx + m->ww, sy, rx + rw - m->wx - m->ww, sh, o) > 0)
			rw = m->wx + m->ww - gap - rx;
	}
	if (sel)
		carouselplace(sel, cx, cy, cw, ch);
	if (l)
		carouselplace(l, lx, sy, lw, sh);
	if (r)
		carouselplace(r, rx, sy, rw, sh);
	for (c = nexttiled(m->clients); c; c = nexttiled(c->next))
		if (c != sel && c != l && c != r)
			XMoveWindow(dpy, c->win, WIDTH(c) * -2, c->y);
	carouselpeek(m, 0, l);
	carouselpeek(m, 1, r);
}
