#pragma once

#include <sys/types.h>

#include "core.h"

typedef struct {
	char *id;
	char **programs;
	unsigned int nprograms;
	char *layout;
	const Layout *mode;
	int locked, fullscreen, overlay, closeonclick;
	int maxwidth, maxheight;
	Clay_Color overlaycolor;
	pid_t *pids;
	unsigned int npids;
} Scratchpad;

extern Scratchpad scratchpads[MAXSCRATCHPADS];
extern unsigned int nscratchpads;

int addscratchpad(const Scratchpad *s);
void clearscratchpads(void);
void closescratchpad(Monitor *m);
unsigned int remapscratchpads(int *map);
void restorescratchpads(void);
int scratchpadindex(const char *id);
int spbuttonpress(XEvent *e);
void sparea(Monitor *m, int *x, int *y, int *w, int *h);
const Layout *splayout(unsigned int i);
int splocked(Monitor *m);
unsigned int spmatch(Window w);
const Layout *spmode(unsigned int i);
Monitor *spmonitor(unsigned int sp);
void spoverlay(Monitor *m);
void spcloseempty(Monitor *m);
void sprestack(Monitor *m);
void togglescratchpad(unsigned int i);
void unloadscratchpads(void);
