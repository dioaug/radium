#pragma once

#include <X11/Xlib.h>

#include "../draw.h"

enum { CompositorGLX, CompositorEGL };

typedef struct {
	Clay_CornerRadius radius;
	float opacity;
	Shadow shadow;
	Outline outline;
} CompositorStyle;

void compositor_cleanup(void);
void compositor_enable(int enable, int backend);
void compositor_setstyle(Window w, const CompositorStyle *s);
void compositor_unsetstyle(Window w);
int compositor_xerror(Display *d, XErrorEvent *ee);
