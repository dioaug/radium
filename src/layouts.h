#pragma once

#include "core.h"

int addlayout(const char *id, const char *name, const char *symbol, void (*arrange)(Monitor *));
void carouselpeek(Monitor *m, int i, Client *c);
void carouselsides(Client *c, Client **l, Client **r);
void clearlayouts(void);
void freeoldlayouts(void);
const Layout *getlayout(const char *id);
Client *peektoclient(Window w);
const Layout *relayout(const Layout *l, unsigned int i);
void resizetiled(Client *c, int x, int y, int w, int h);
const Layout *taglayout(unsigned int i);
void unloadlayouts(void);

void monocle(Monitor *m);
void spiral(Monitor *m);
void carousel(Monitor *m);

extern const Layout *defaultlayout;
