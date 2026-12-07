#pragma once

#include <X11/Xlib.h>
#include <GL/gl.h>
#include <GL/glx.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "compositor.h"

typedef struct {
	GLXPixmap glx;
	EGLImageKHR image;
	GLuint id;
	int yinverted;
	int opaque;
} Texture;

int render_init(Display *d, int screen, Window target, int backend, char *error, size_t size);
void render_cleanup(void);
int render_bind(Texture *t, Pixmap pixmap, int depth);
void render_rebind(Texture *t);
void render_unbind(Texture *t);
void render_extents(int x, int y, int w, int h, const CompositorStyle *s, int e[4]);
int render_age(void);
void render_begin(int width, int height);
void render_clip(int x, int y, int w, int h);
void render_shadow(int x, int y, int w, int h, const CompositorStyle *s);
void render_outline(int x, int y, int w, int h, const CompositorStyle *s);
void render_window(const Texture *t, int x, int y, int w, int h, const XRectangle *rects, int nrects, int border, const CompositorStyle *s);
void render_end(void);
