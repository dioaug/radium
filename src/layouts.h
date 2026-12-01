#pragma once

#include "core.h"

int addlayout(const char *id, const char *name, const char *symbol, void (*arrange)(Monitor *));
void carouselpeek(Monitor *m, int i, Client *c);
void carouselsides(Client *c, Client **l, Client **r);
void clearlayouts(void);
void freeoldlayouts(void);
const Layout *getlayout(const char *id);
const Layout *getmode(const char *id);
Client *peektoclient(Window w);
const Layout *relayout(const Layout *l, unsigned int i);
void resizetiled(Client *c, int x, int y, int w, int h);
const Layout *taglayout(unsigned int i);
const Layout *topmode(unsigned int active);
void unloadlayouts(void);

void maximized(Monitor *m);
void spiral(Monitor *m);
void carousel(Monitor *m);

extern const Layout *defaultlayout;
