/* See LICENSE file for copyright and license details. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>

#include "layouts.h"
#include "scratchpads.h"
#include "ui/bar/modules/systray.h"
#include "ui/styles.h"

Scratchpad scratchpads[MAXSCRATCHPADS];
unsigned int nscratchpads;

static Scratchpad old[MAXSCRATCHPADS];
static unsigned int nold;

static void
freescratchpad(Scratchpad *s)
{
	unsigned int i;

	for (i = 0; i < s->nprograms; i++)
		free(s->programs[i]);
	free(s->programs);
	free(s->id);
	free(s->layout);
	free(s->pids);
	memset(s, 0, sizeof(*s));
}

int
addscratchpad(const Scratchpad *s)
{
	Scratchpad *d;
	unsigned int i;

	if (nscratchpads >= MAXSCRATCHPADS || scratchpadindex(s->id) >= 0)
		return 0;
	d = &scratchpads[nscratchpads++];
	*d = *s;
	d->id = estrdup(s->id);
	d->layout = s->layout ? estrdup(s->layout) : NULL;
	d->programs = ecalloc(s->nprograms, sizeof(char *));
	for (i = 0; i < s->nprograms; i++)
		d->programs[i] = estrdup(s->programs[i]);
	d->pids = NULL;
	d->npids = 0;
	return 1;
}

void
clearscratchpads(void)
{
	while (nscratchpads)
		freescratchpad(&scratchpads[--nscratchpads]);
}

void
unloadscratchpads(void)
{
	while (nold)
		freescratchpad(&old[--nold]);
	memcpy(old, scratchpads, nscratchpads * sizeof(*scratchpads));
	memset(scratchpads, 0, sizeof(scratchpads));
	nold = nscratchpads;
	nscratchpads = 0;
}

void
restorescratchpads(void)
{
	unsigned int i;

	if (!nscratchpads)
		for (i = 0; i < nold; i++)
			addscratchpad(&old[i]);
}

unsigned int
remapscratchpads(int *map)
{
	unsigned int i, n = nold;
	Scratchpad *s;

	for (i = 0; i < n; i++) {
		map[i] = scratchpadindex(old[i].id);
		if (map[i] >= 0 && !(s = &scratchpads[map[i]])->pids) {
			s->pids = old[i].pids;
			s->npids = old[i].npids;
			old[i].pids = NULL;
		}
	}
	while (nold)
		freescratchpad(&old[--nold]);
	return n;
}

int
scratchpadindex(const char *id)
{
	unsigned int i;

	for (i = 0; id && i < nscratchpads; i++)
		if (!strcmp(scratchpads[i].id, id))
			return i;
	return -1;
}

const Layout *
spmode(unsigned int i)
{
	return i < nscratchpads ? scratchpads[i].mode : NULL;
}

const Layout *
splayout(unsigned int i)
{
	return i < nscratchpads && scratchpads[i].layout ? getlayout(scratchpads[i].layout) : NULL;
}

void
sparea(Monitor *m, int *x, int *y, int *w, int *h)
{
	Scratchpad *s = &scratchpads[m->sp - 1];

	if (s->fullscreen) {
		*x = m->mx;
		*y = m->my;
		*w = m->mw;
		*h = m->mh;
	}
	if (s->maxwidth && *w > s->maxwidth) {
		*x += (*w - s->maxwidth) / 2;
		*w = s->maxwidth;
	}
	if (s->maxheight && *h > s->maxheight) {
		*y += (*h - s->maxheight) / 2;
		*h = s->maxheight;
	}
}

int
splocked(Monitor *m)
{
	return m && m->sp && scratchpads[m->sp - 1].locked;
}

Monitor *
spmonitor(unsigned int sp)
{
	Monitor *m;

	for (m = mons; m; m = m->next)
		if (m->sp == sp)
			return m;
	return selmon;
}

static int
procstat(pid_t pid, pid_t *ppid, pid_t *sid)
{
	char path[32], buf[512], *p;
	int pp, pg, s;
	size_t n;
	FILE *f;

	snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
	if (!(f = fopen(path, "r")))
		return 0;
	n = fread(buf, 1, sizeof buf - 1, f);
	fclose(f);
	buf[n] = '\0';
	if (!(p = strrchr(buf, ')')) || sscanf(p + 1, " %*c %d %d %d", &pp, &pg, &s) != 3)
		return 0;
	*ppid = pp;
	*sid = s;
	return 1;
}

static pid_t
winpid(Window w)
{
	static Atom netwmpid;
	unsigned char *p = NULL;
	unsigned long n, extra;
	int format;
	Atom type;
	pid_t pid = 0;

	if (!netwmpid)
		netwmpid = XInternAtom(dpy, "_NET_WM_PID", False);
	if (XGetWindowProperty(dpy, w, netwmpid, 0, 1, False, XA_CARDINAL, &type, &format, &n, &extra, &p) == Success
	&& p && n == 1 && format == 32)
		pid = *(long *)p;
	XFree(p);
	return pid;
}

unsigned int
spmatch(Window w)
{
	pid_t pid = winpid(w), ppid, sid;
	unsigned int i, j, depth;

	for (depth = 0; pid > 1 && depth < 64 && procstat(pid, &ppid, &sid); depth++, pid = ppid)
		for (i = 0; i < nscratchpads; i++)
			for (j = 0; j < scratchpads[i].npids; j++)
				if (scratchpads[i].pids[j] > 0 && (scratchpads[i].pids[j] == pid || scratchpads[i].pids[j] == sid))
					return i + 1;
	return 0;
}

static int
alive(const Scratchpad *s)
{
	unsigned int i;

	for (i = 0; i < s->npids; i++)
		if (s->pids[i] > 0 && (!kill(s->pids[i], 0) || !kill(-s->pids[i], 0) || errno == EPERM))
			return 1;
	return 0;
}

static void
start(Scratchpad *s)
{
	const char *argv[] = { "/bin/sh", "-c", NULL, NULL };
	unsigned int i;

	free(s->pids);
	s->pids = ecalloc(s->nprograms, sizeof(pid_t));
	s->npids = s->nprograms;
	for (i = 0; i < s->nprograms; i++) {
		argv[2] = s->programs[i];
		s->pids[i] = spawnfd(argv, -1);
	}
}

void
spoverlay(Monitor *m)
{
	XSetWindowAttributes wa = {
		.override_redirect = True,
		.background_pixel = 0,
		.border_pixel = 0,
		.colormap = cmap,
		.event_mask = ButtonPressMask,
	};
	XClassHint ch = { "radium", "radium" };
	Scratchpad *s = m->sp ? &scratchpads[m->sp - 1] : NULL;

	if (!s || !s->overlay) {
		if (m->spoverlay)
			XUnmapWindow(dpy, m->spoverlay);
		return;
	}
	if (!m->spoverlay) {
		m->spoverlay = XCreateWindow(dpy, DefaultRootWindow(dpy), 0, 0, 1, 1, 0, depth, InputOutput, visual,
			CWOverrideRedirect|CWBackPixel|CWBorderPixel|CWColormap|CWEventMask, &wa);
		XSetClassHint(dpy, m->spoverlay, &ch);
	}
	XSetWindowBackground(dpy, m->spoverlay, ui_styles_pixel(s->overlaycolor));
	if (s->fullscreen)
		XMoveResizeWindow(dpy, m->spoverlay, m->mx, m->my, m->mw, m->mh);
	else
		XMoveResizeWindow(dpy, m->spoverlay, m->wx, m->wy, m->ww, m->wh);
	XMapWindow(dpy, m->spoverlay);
	XClearWindow(dpy, m->spoverlay);
}

void
sprestack(Monitor *m)
{
	Scratchpad *s = &scratchpads[m->sp - 1];
	unsigned int n = 0, k, pass;
	Window *wins, tray;
	Client *c;

	for (c = m->clients; c; c = c->next)
		n++;
	wins = ecalloc(2 * n + 3, sizeof(Window));
	n = 0;
	for (pass = 0; pass < 3; pass++)
		for (c = m->stack; c; c = c->snext) {
			if (c->sp != m->sp)
				continue;
			k = c->isfullscreen ? 0 : c->isfloating || !LAYOUT(m)->arrange ? 1 : 2;
			if (k != pass)
				continue;
			if (c->resizewin)
				wins[n++] = c->resizewin;
			wins[n++] = c->win;
		}
	if (!s->fullscreen) {
		if ((tray = systraywin(m)))
			wins[n++] = tray;
		wins[n++] = m->barwin;
	}
	if (s->overlay && m->spoverlay)
		wins[n++] = m->spoverlay;
	if (n) {
		XRaiseWindow(dpy, wins[0]);
		XRestackWindows(dpy, wins, n);
	}
	free(wins);
}

void
closescratchpad(Monitor *m)
{
	Client *c;

	if (!m || !m->sp)
		return;
	m->pertag->curtag = m->sptag;
	loadslot(m, m->sptag);
	m->sp = m->ctx = 0;
	if (m->spoverlay)
		XUnmapWindow(dpy, m->spoverlay);
	if (m == selmon)
		focus(m->pertag->sel[m->sptag]);
	else {
		for (c = m->stack; c && !ISACTIVE(c); c = c->snext);
		m->sel = c;
	}
	arrange(m);
}

void
spcloseempty(Monitor *m)
{
	Client *c;

	if (!m || !m->sp)
		return;
	for (c = m->clients; c && c->sp != m->sp; c = c->next);
	if (!c)
		closescratchpad(m);
}

static void
openscratchpad(Monitor *m, unsigned int i)
{
	Monitor *o;
	Client *c, *next;
	unsigned int k;
	int found = 0;

	for (o = mons; o; o = o->next)
		if (o->sp && (o == m || o->sp == i + 1))
			closescratchpad(o);
	for (o = mons; o; o = o->next)
		for (c = o->clients; c; c = next) {
			next = c->next;
			if (c->sp != i + 1)
				continue;
			found = 1;
			if (o == m)
				continue;
			for (k = 0; k < NSLOTS; k++)
				if (o->pertag->sel[k] == c)
					o->pertag->sel[k] = NULL;
			detach(c);
			detachstack(c);
			c->mon = m;
			attachbottom(c);
			attachstack(c);
			if (c->isfullscreen)
				resizeclient(c, m->mx, m->my, m->mw, m->mh, 0);
			else if (c->isfloating) {
				c->x += m->wx - o->wx;
				c->y += m->wy - o->wy;
			}
		}
	m->sptag = m->pertag->curtag;
	m->sp = m->ctx = i + 1;
	m->pertag->curtag = SPSLOT(i);
	loadslot(m, SPSLOT(i));
	if (!found && !alive(&scratchpads[i]))
		start(&scratchpads[i]);
	focus(m->pertag->sel[SPSLOT(i)]);
	arrange(m);
}

void
togglescratchpad(unsigned int i)
{
	if (!selmon || i >= nscratchpads)
		return;
	if (selmon->sp == i + 1)
		closescratchpad(selmon);
	else
		openscratchpad(selmon, i);
}

int
spbuttonpress(XEvent *e)
{
	Monitor *m;

	for (m = mons; m; m = m->next)
		if (m->spoverlay && e->xbutton.window == m->spoverlay) {
			if (m->sp && scratchpads[m->sp - 1].closeonclick) {
				if (m != selmon) {
					unfocus(selmon->sel, 1);
					selmon = m;
				}
				closescratchpad(m);
			}
			return 1;
		}
	return 0;
}
