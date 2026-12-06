/* See LICENSE file for copyright and license details. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "layouts.h"
#include "scratchpads.h"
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

static int
cmpint(const void *a, const void *b)
{
	return (*(const int *)a > *(const int *)b) - (*(const int *)a < *(const int *)b);
}

static int
dividerat(const Dividers *d, int axis, int e, int size)
{
	unsigned int i;
	float off;

	for (i = 0; i < d->n[axis]; i++) {
		off = d->d[axis][i].at * size - e;
		if (off >= -1 && off <= 1)
			return i;
	}
	return -1;
}

static int
edges(Monitor *m, int axis, int **pos)
{
	Client *c;
	int i, j, n = 2;

	for (c = m->clients; c; c = c->next)
		n += 2 * c->laidout;
	*pos = ecalloc(n, sizeof(int));
	(*pos)[1] = axis ? m->lh : m->lw;
	for (i = 2, c = m->clients; c; c = c->next)
		if (c->laidout) {
			(*pos)[i++] = axis ? c->ty - m->ly : c->tx - m->lx;
			(*pos)[i++] = axis ? c->ty + c->th - m->ly : c->tx + c->tw - m->lx;
		}
	qsort(*pos, n, sizeof(int), cmpint);
	for (i = j = 1; i < n; i++)
		if ((*pos)[i] != (*pos)[j - 1])
			(*pos)[j++] = (*pos)[i];
	return j;
}

static void
warp(Monitor *m, int axis, const int *pos, int *out, int n)
{
	const Dividers *d = tagdividers(m);
	int i, k, size = axis ? m->lh : m->lw, min = 2 * (gappx + borderwidth) + 32;

	for (i = 0; i < n; i++) {
		out[i] = pos[i];
		if (pos[i] > 0 && pos[i] < size && (k = dividerat(d, axis, pos[i], size)) >= 0)
			out[i] += lroundf(d->d[axis][k].by * size);
	}
	for (i = 1; i < n; i++)
		if (pos[i] > 0 && pos[i] < size)
			out[i] = MAX(out[i], out[i - 1] + MIN(pos[i] - pos[i - 1], min));
	for (i = n - 2; i >= 0; i--)
		if (pos[i] > 0 && pos[i] < size)
			out[i] = MIN(out[i], out[i + 1] - MIN(pos[i + 1] - pos[i], min));
}

static int
warped(const int *pos, const int *out, int n, int e)
{
	const int *p = bsearch(&e, pos, n, sizeof(int), cmpint);

	return p ? out[p - pos] : e;
}

static void
placegapped(Client *c, int x, int y, int w, int h)
{
	Monitor *m = c->mon;
	int bw = borderwidth, gap = gappx;
	int l = x == m->lx ? gap : gap / 2;
	int t = y == m->ly ? gap : gap / 2;
	int r = x + w == m->lx + m->lw ? gap : gap / 2;
	int b = y + h == m->ly + m->lh ? gap : gap / 2;

	resize(c, x + l, y + t, w - 2 * bw - l - r, h - 2 * bw - t - b, bw, 0);
}

int
addlayout(const char *id, const char *name, const char *symbol, void (*arrange)(Monitor *))
{
	if (getlayout(id))
		return 0;
	if (!customlayouts)
		customlayouts = dynarray_create(Layout);
	dynarray_push(customlayouts, ((Layout){ estrdup(id), estrdup(name), estrdup(symbol), arrange }));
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
		x1 = MAX(c->x, m->lx);
		x2 = MIN(c->x + WIDTH(c), m->lx + m->lw);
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

int
dividerpos(Monitor *m, int axis, int e)
{
	int n, *pos, *out;

	n = edges(m, axis, &pos);
	out = ecalloc(n, sizeof(int));
	warp(m, axis, pos, out, n);
	e = warped(pos, out, n, e);
	free(pos);
	free(out);
	return e;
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

void
placetiled(Monitor *m)
{
	int *pos[2], *out[2], n[2], k, x, y, w, h;
	Client *c;

	for (c = m->clients; c && !c->laidout; c = c->next);
	if (!c)
		return;
	for (k = 0; k < 2; k++) {
		n[k] = edges(m, k, &pos[k]);
		out[k] = ecalloc(n[k], sizeof(int));
		warp(m, k, pos[k], out[k], n[k]);
	}
	for (c = m->clients; c; c = c->next) {
		if (!c->laidout)
			continue;
		x = warped(pos[0], out[0], n[0], c->tx - m->lx);
		y = warped(pos[1], out[1], n[1], c->ty - m->ly);
		w = warped(pos[0], out[0], n[0], c->tx + c->tw - m->lx) - x;
		h = warped(pos[1], out[1], n[1], c->ty + c->th - m->ly) - y;
		placegapped(c, m->lx + x, m->ly + y, w, h);
	}
	for (k = 0; k < 2; k++) {
		free(pos[k]);
		free(out[k]);
	}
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
	c->tx = x;
	c->ty = y;
	c->tw = w;
	c->th = h;
	c->laidout = 1;
}

void
resizetowards(Client *c, int dir, int px)
{
	Monitor *m = c->mon;
	int axis = dir >= 2, s = dir % 2 ? 1 : -1, e;

	if (c->isfullscreen || dir < 0 || dir > 3 || splocked(m))
		return;
	if (c->isfloating || !LAYOUT(m)->arrange) {
		resize(c, c->x, c->y, c->w + (axis ? 0 : s * px), c->h + (axis ? s * px : 0), c->bw, 1);
		return;
	}
	if ((e = tiledivider(c, axis, s)) < 0)
		return;
	setdivider(m, axis, e, dividerpos(m, axis, e) + s * px);
	arrange(m);
}

void
setdivider(Monitor *m, int axis, int e, int to)
{
	Dividers *d = tagdividers(m);
	int size = axis ? m->lh : m->lw, k, n, *pos, *out;

	n = edges(m, axis, &pos);
	if (e <= 0 || e >= size || !bsearch(&e, pos, n, sizeof(int), cmpint)) {
		free(pos);
		return;
	}
	if ((k = dividerat(d, axis, e, size)) < 0) {
		if (d->n[axis] == MAXDIVIDERS)
			memmove(d->d[axis], d->d[axis] + 1, --d->n[axis] * sizeof(Divider));
		k = d->n[axis]++;
		d->d[axis][k].at = (float)e / size;
	}
	d->d[axis][k].by = (float)(to - e) / size;
	out = ecalloc(n, sizeof(int));
	warp(m, axis, pos, out, n);
	if ((to = warped(pos, out, n, e)) == e)
		d->d[axis][k] = d->d[axis][--d->n[axis]];
	else
		d->d[axis][k].by = (float)(to - e) / size;
	free(pos);
	free(out);
}

const Layout *
taglayout(unsigned int i)
{
	const Layout *l = i > MAXTAGS ? splayout(i - MAXTAGS - 1) : i && i <= ntags ? getlayout(tags[i - 1].layout) : NULL;

	return l ? l : defaultlayout;
}

int
tiledivider(Client *c, int axis, int s)
{
	Monitor *m = c->mon;
	int size = axis ? m->lh : m->lw;
	int a = axis ? c->ty - m->ly : c->tx - m->lx;
	int b = a + (axis ? c->th : c->tw);
	int e = s < 0 ? (a > 0 ? a : b) : (b < size ? b : a);

	return c->laidout && e > 0 && e < size ? e : -1;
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
		if (ISACTIVE(c))
			n++;
	if (n > 0) /* override layout symbol */
		snprintf(m->ltsymbol, sizeof m->ltsymbol, " %d", n);
	for (c = m->stack; c && (!ISACTIVE(c) || c->isfloating); c = c->snext)
	;
		if (c && !c->isfloating) {
			XMoveWindow(dpy, c->win, m->wx, m->wy);
				resize(c, m->wx, m->wy, m->ww, m->wh, 0, 0);
			c = c->snext;
		}
		for (; c; c = c->snext)
			if (!c->isfloating && ISACTIVE(c))
				XMoveWindow(dpy, c->win, WIDTH(c) * -2, c->y);
}

void
spiral(Monitor *m)
{
	unsigned int i = 0;
	int x = m->wx, y = m->wy, w = m->ww, h = m->wh, part;
	Client *c, *next;

	for (c = nexttiled(m->clients); c; c = next) {
		next = nexttiled(c->next);
		if (!next || (i % 2 ? h : w) / 2 <= 2 * c->bw) {
			resizetiled(c, x, y, w, h);
			continue;
		}
		part = i ? (i % 2 ? h : w) / 2 : (int)(m->ww * m->mfact);
		switch (i++ % 4) {
		case 0:
			resizetiled(c, x, y, part, h);
			x += part;
			w -= part;
			break;
		case 1:
			resizetiled(c, x, y, w, part);
			y += part;
			h -= part;
			break;
		case 2:
			resizetiled(c, x + w - part, y, part, h);
			w -= part;
			break;
		case 3:
			resizetiled(c, x, y + h - part, w, part);
			h -= part;
			break;
		}
	}
}

static void
carouselplace(Client *c, int x, int y, int w, int h)
{
	XMoveWindow(dpy, c->win, x, y);
	resize(c, x, y, w - 2 * borderwidth, h - 2 * borderwidth, borderwidth, 0);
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

	for (sel = m->stack; sel && (!ISACTIVE(sel) || sel->isfloating); sel = sel->snext);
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
