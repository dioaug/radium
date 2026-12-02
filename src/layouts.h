#pragma once

#include "core.h"

int addlayout(const char *id, const char *name, const char *symbol, void (*arrange)(Monitor *));
void carouselpeek(Monitor *m, int i, Client *c);
void carouselsides(Client *c, Client **l, Client **r);
void clearlayouts(void);
int dividerpos(Monitor *m, int axis, int e);
void freeoldlayouts(void);
const Layout *getlayout(const char *id);
const Layout *getmode(const char *id);
Client *peektoclient(Window w);
void placetiled(Monitor *m);
const Layout *relayout(const Layout *l, unsigned int i);
void resizetiled(Client *c, int x, int y, int w, int h);
void resizetowards(Client *c, int dir, int px);
void setdivider(Monitor *m, int axis, int e, int to);
const Layout *taglayout(unsigned int i);
int tiledivider(Client *c, int axis, int s);
const Layout *topmode(unsigned int active);
void unloadlayouts(void);

void maximized(Monitor *m);
void spiral(Monitor *m);
void carousel(Monitor *m);

extern const Layout *defaultlayout;
