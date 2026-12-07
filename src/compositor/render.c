/* See LICENSE file for copyright and license details. */
#define GL_GLEXT_PROTOTYPES
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glx.h>
#include <GL/glxext.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "../util.h"
#include "render.h"

enum { ProgramWindow, ProgramShadow, ProgramLast };
enum { UniScreen, UniOrigin, UniSize, UniRadius, UniBorder, UniOpacity, UniOpaque, UniFlip,
	UniBox, UniBoxRadius, UniSigma, UniColor, UniLast };

typedef struct {
	GLXFBConfig config;
	int format;
	int yinverted;
	int state;
} PixmapConfig;

static const char *uniforms[UniLast] = { "screen", "origin", "size", "radius", "border", "opacity", "opaque", "flip",
	"box", "boxradius", "sigma", "color" };

static const char *vertexshader =
#include "shaders/window.vert.h"
;

static const char *fragmentshaders[ProgramLast] = {
#include "shaders/window.frag.h"
	,
#include "shaders/shadow.frag.h"
};

static Display *display;
static int screen;
static GLXContext context;
static GLXWindow drawable;
static GLuint programs[ProgramLast];
static GLint locations[ProgramLast][UniLast];
static PixmapConfig pixmapconfigs[33];
static PFNGLXBINDTEXIMAGEEXTPROC bindteximage;
static PFNGLXRELEASETEXIMAGEEXTPROC releaseteximage;
static EGLDisplay edisplay = EGL_NO_DISPLAY;
static EGLContext econtext = EGL_NO_CONTEXT;
static EGLSurface esurface = EGL_NO_SURFACE;
static PFNEGLCREATEIMAGEKHRPROC createimage;
static PFNEGLDESTROYIMAGEKHRPROC destroyimage;
static void (*imagetexture)(GLenum target, void *image);
static int backend;
static int width, height, bufferage;

static int
attrib(GLXFBConfig config, int attribute)
{
	int v = 0;

	glXGetFBConfigAttrib(display, config, attribute, &v);
	return v;
}

static int
hasextension(const char *list, const char *name)
{
	size_t n = strlen(name);
	const char *p;

	for (p = list; p && (p = strstr(p, name)); p += n)
		if ((p == list || p[-1] == ' ') && (!p[n] || p[n] == ' '))
			return 1;
	return 0;
}

static void (*
proc(const char *name))(void)
{
	if (backend == CompositorEGL)
		return eglGetProcAddress(name);
	return glXGetProcAddressARB((const GLubyte *)name);
}

static GLuint
shader(GLenum type, const char *source, char *error, size_t size)
{
	GLuint s = glCreateShader(type);
	GLint ok;
	char log[512] = "";

	glShaderSource(s, 1, &source, NULL);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (ok)
		return s;
	glGetShaderInfoLog(s, sizeof log, NULL, log);
	snprintf(error, size, "a shader doesn't compile: %s", log);
	glDeleteShader(s);
	return 0;
}

static GLuint
program(const char *fragment, char *error, size_t size)
{
	GLuint p, v, f;
	GLint ok;
	char log[512] = "";

	if (!(v = shader(GL_VERTEX_SHADER, vertexshader, error, size)))
		return 0;
	if (!(f = shader(GL_FRAGMENT_SHADER, fragment, error, size))) {
		glDeleteShader(v);
		return 0;
	}
	p = glCreateProgram();
	glAttachShader(p, v);
	glAttachShader(p, f);
	glBindAttribLocation(p, 0, "vertex");
	glLinkProgram(p);
	glDeleteShader(v);
	glDeleteShader(f);
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if (ok)
		return p;
	glGetProgramInfoLog(p, sizeof log, NULL, log);
	snprintf(error, size, "a shader doesn't link: %s", log);
	glDeleteProgram(p);
	return 0;
}

static PixmapConfig *
pixmapconfig(int depth)
{
	PixmapConfig *pc = NULL;
	GLXFBConfig *configs;
	XVisualInfo *vi;
	int i, n, rgb, rgba, score, best = -1, bestscore = 0;

	if (depth < 1 || depth >= (int)LENGTH(pixmapconfigs))
		return NULL;
	pc = &pixmapconfigs[depth];
	if (pc->state)
		return pc->state > 0 ? pc : NULL;
	pc->state = -1;
	if (!(configs = glXGetFBConfigs(display, screen, &n)))
		return NULL;
	for (i = 0; i < n; i++) {
		if (!(vi = glXGetVisualFromFBConfig(display, configs[i])))
			continue;
		score = vi->depth;
		XFree(vi);
		if (score != depth || !(attrib(configs[i], GLX_DRAWABLE_TYPE) & GLX_PIXMAP_BIT)
		|| !(attrib(configs[i], GLX_RENDER_TYPE) & GLX_RGBA_BIT)
		|| !(attrib(configs[i], GLX_BIND_TO_TEXTURE_TARGETS_EXT) & GLX_TEXTURE_2D_BIT_EXT))
			continue;
		rgb = attrib(configs[i], GLX_BIND_TO_TEXTURE_RGB_EXT);
		rgba = attrib(configs[i], GLX_BIND_TO_TEXTURE_RGBA_EXT);
		if (depth == 32 ? !rgba : !rgb && !rgba)
			continue;
		score = (attrib(configs[i], GLX_SAMPLES) > 0) * 1000 + attrib(configs[i], GLX_DOUBLEBUFFER) * 100
			+ attrib(configs[i], GLX_DEPTH_SIZE) + attrib(configs[i], GLX_STENCIL_SIZE);
		if (best >= 0 && score >= bestscore)
			continue;
		best = i;
		bestscore = score;
		pc->format = depth == 32 || !rgb ? GLX_TEXTURE_FORMAT_RGBA_EXT : GLX_TEXTURE_FORMAT_RGB_EXT;
	}
	if (best >= 0) {
		pc->config = configs[best];
		pc->yinverted = attrib(configs[best], GLX_Y_INVERTED_EXT) != False;
		pc->state = 1;
	}
	XFree(configs);
	return pc->state > 0 ? pc : NULL;
}

static void
quad(float x, float y, float w, float h)
{
	GLfloat v[] = { x, y, x + w, y, x + w, y + h, x, y + h };

	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, v);
	glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

static void
clampradii(float r[4], float w, float h)
{
	int i;

	for (i = 0; i < 4; i++)
		r[i] = MAX(0, MIN(r[i], MIN(w, h) / 2));
}

static void
radii(Clay_CornerRadius c, float w, float h, float r[4])
{
	r[0] = c.topLeft;
	r[1] = c.topRight;
	r[2] = c.bottomRight;
	r[3] = c.bottomLeft;
	clampradii(r, w, h);
}

static float
spreadradius(float r, float spread)
{
	if (spread < 0)
		return MAX(r + spread, 0);
	if (r < spread)
		return r + spread * (1 + powf(r / spread - 1, 3));
	return r + spread;
}

static int
shadowquad(int x, int y, int w, int h, const CompositorStyle *s, float q[4])
{
	const Shadow *sh = &s->shadow;
	float bw = w + 2 * sh->spread, bh = h + 2 * sh->spread, m = ceilf(3 * (sh->blur / 2)) + 1;

	if (sh->color.a * s->opacity <= 0 || bw <= 0 || bh <= 0)
		return 0;
	q[0] = x + sh->x - sh->spread - m;
	q[1] = y + sh->y - sh->spread - m;
	q[2] = bw + 2 * m;
	q[3] = bh + 2 * m;
	return 1;
}

static int
outlinequad(int x, int y, int w, int h, const CompositorStyle *s, float q[4])
{
	const Outline *o = &s->outline;

	if (o->color.a * s->opacity <= 0 || o->width <= 0)
		return 0;
	q[0] = x - o->width - 1;
	q[1] = y - o->width - 1;
	q[2] = w + 2 * o->width + 2;
	q[3] = h + 2 * o->width + 2;
	return 1;
}

static void
use(int p, int x, int y, int w, int h)
{
	glUseProgram(programs[p]);
	glUniform2f(locations[p][UniScreen], width, height);
	glUniform2f(locations[p][UniOrigin], x, y);
	glUniform2f(locations[p][UniSize], w, h);
}

static int
initglx(Window target, Visual *visual, char *error, size_t size)
{
	PFNGLXSWAPINTERVALEXTPROC swapext;
	PFNGLXSWAPINTERVALMESAPROC swapmesa;
	GLXFBConfig *configs, config = NULL;
	const char *extensions;
	int i, n, major, minor, score, bestscore = 0;

	if (!glXQueryVersion(display, &major, &minor) || (major == 1 && minor < 3)) {
		snprintf(error, size, "it needs GLX 1.3");
		return 0;
	}
	extensions = glXQueryExtensionsString(display, screen);
	if (!hasextension(extensions, "GLX_EXT_texture_from_pixmap")
	|| !(bindteximage = (PFNGLXBINDTEXIMAGEEXTPROC)proc("glXBindTexImageEXT"))
	|| !(releaseteximage = (PFNGLXRELEASETEXIMAGEEXTPROC)proc("glXReleaseTexImageEXT"))) {
		snprintf(error, size, "OpenGL has no GLX_EXT_texture_from_pixmap, "
			"try radium.preferences.compositor.backend = \"egl\"");
		return 0;
	}
	if ((configs = glXGetFBConfigs(display, screen, &n))) {
		for (i = 0; i < n; i++) {
			if (attrib(configs[i], GLX_VISUAL_ID) != (int)XVisualIDFromVisual(visual)
			|| !attrib(configs[i], GLX_DOUBLEBUFFER) || !(attrib(configs[i], GLX_RENDER_TYPE) & GLX_RGBA_BIT)
			|| !(attrib(configs[i], GLX_DRAWABLE_TYPE) & GLX_WINDOW_BIT))
				continue;
			score = (attrib(configs[i], GLX_SAMPLES) > 0) * 1000
				+ attrib(configs[i], GLX_DEPTH_SIZE) + attrib(configs[i], GLX_STENCIL_SIZE);
			if (!config || score < bestscore) {
				config = configs[i];
				bestscore = score;
			}
		}
		XFree(configs);
	}
	if (!config) {
		snprintf(error, size, "OpenGL has no double buffered config for the screen's visual");
		return 0;
	}
	if (!(context = glXCreateNewContext(display, config, GLX_RGBA_TYPE, NULL, True))) {
		snprintf(error, size, "it can't create an OpenGL context");
		return 0;
	}
	drawable = glXCreateWindow(display, config, target, NULL);
	if (!glXMakeContextCurrent(display, drawable, drawable, context)) {
		snprintf(error, size, "it can't use its OpenGL context");
		return 0;
	}
	if (hasextension(extensions, "GLX_EXT_swap_control")
	&& (swapext = (PFNGLXSWAPINTERVALEXTPROC)proc("glXSwapIntervalEXT")))
		swapext(display, drawable, 1);
	else if (hasextension(extensions, "GLX_MESA_swap_control")
	&& (swapmesa = (PFNGLXSWAPINTERVALMESAPROC)proc("glXSwapIntervalMESA")))
		swapmesa(1);
	bufferage = hasextension(extensions, "GLX_EXT_buffer_age");
	return 1;
}

static EGLint
eglattrib(EGLConfig config, EGLint attribute)
{
	EGLint v = 0;

	eglGetConfigAttrib(edisplay, config, attribute, &v);
	return v;
}

static int
initegl(Window target, Visual *visual, char *error, size_t size)
{
	static const EGLint attrs[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
	EGLConfig *configs, config = NULL;
	EGLint i, n = 0, score, bestscore = 0;
	const char *extensions;

	if ((edisplay = eglGetPlatformDisplay(EGL_PLATFORM_X11_KHR, display, NULL)) == EGL_NO_DISPLAY
	|| !eglInitialize(edisplay, NULL, NULL)) {
		edisplay = EGL_NO_DISPLAY;
		snprintf(error, size, "EGL can't use the X11 display");
		return 0;
	}
	extensions = eglQueryString(edisplay, EGL_EXTENSIONS);
	if (!hasextension(extensions, "EGL_KHR_image_pixmap")
	|| !(createimage = (PFNEGLCREATEIMAGEKHRPROC)proc("eglCreateImageKHR"))
	|| !(destroyimage = (PFNEGLDESTROYIMAGEKHRPROC)proc("eglDestroyImageKHR"))) {
		snprintf(error, size, "EGL has no EGL_KHR_image_pixmap");
		return 0;
	}
	if (!eglBindAPI(EGL_OPENGL_API)) {
		snprintf(error, size, "EGL has no desktop OpenGL");
		return 0;
	}
	if (eglChooseConfig(edisplay, attrs, NULL, 0, &n) && n > 0) {
		configs = ecalloc(n, sizeof(*configs));
		if (eglChooseConfig(edisplay, attrs, configs, n, &n)) {
			for (i = 0; i < n; i++) {
				if (eglattrib(configs[i], EGL_NATIVE_VISUAL_ID) != (EGLint)XVisualIDFromVisual(visual))
					continue;
				score = (eglattrib(configs[i], EGL_SAMPLES) > 0) * 1000
					+ eglattrib(configs[i], EGL_DEPTH_SIZE) + eglattrib(configs[i], EGL_STENCIL_SIZE);
				if (!config || score < bestscore) {
					config = configs[i];
					bestscore = score;
				}
			}
		}
		free(configs);
	}
	if (!config) {
		snprintf(error, size, "EGL has no config for the screen's visual");
		return 0;
	}
	if ((econtext = eglCreateContext(edisplay, config, EGL_NO_CONTEXT, NULL)) == EGL_NO_CONTEXT) {
		snprintf(error, size, "it can't create an OpenGL context");
		return 0;
	}
	if ((esurface = eglCreateWindowSurface(edisplay, config, (EGLNativeWindowType)target, NULL)) == EGL_NO_SURFACE
	|| !eglMakeCurrent(edisplay, esurface, esurface, econtext)) {
		snprintf(error, size, "it can't use its OpenGL context");
		return 0;
	}
	if (!hasextension((const char *)glGetString(GL_EXTENSIONS), "GL_OES_EGL_image")
	|| !(imagetexture = (void (*)(GLenum, void *))proc("glEGLImageTargetTexture2DOES"))) {
		snprintf(error, size, "OpenGL has no GL_OES_EGL_image");
		return 0;
	}
	eglSwapInterval(edisplay, 1);
	bufferage = hasextension(extensions, "EGL_EXT_buffer_age");
	return 1;
}

int
render_init(Display *d, int s, Window target, int b, char *error, size_t size)
{
	XWindowAttributes wa;
	int i, j;

	display = d;
	screen = s;
	backend = b;
	memset(pixmapconfigs, 0, sizeof pixmapconfigs);
	if (!XGetWindowAttributes(display, target, &wa)) {
		snprintf(error, size, "it has no overlay window");
		return 0;
	}
	if (!(backend == CompositorEGL ? initegl : initglx)(target, wa.visual, error, size))
		return 0;
	for (i = 0; i < ProgramLast; i++) {
		if (!(programs[i] = program(fragmentshaders[i], error, size)))
			return 0;
		for (j = 0; j < UniLast; j++)
			locations[i][j] = glGetUniformLocation(programs[i], uniforms[j]);
	}
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_SCISSOR_TEST);
	glClearColor(0, 0, 0, 1);
	glEnableVertexAttribArray(0);
	return 1;
}

void
render_cleanup(void)
{
	int i;

	if (!display)
		return;
	if (context || econtext)
		for (i = 0; i < ProgramLast; i++)
			if (programs[i])
				glDeleteProgram(programs[i]);
	if (context) {
		glXMakeContextCurrent(display, None, None, NULL);
		glXDestroyContext(display, context);
	}
	if (drawable)
		glXDestroyWindow(display, drawable);
	if (edisplay != EGL_NO_DISPLAY) {
		eglMakeCurrent(edisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		if (econtext != EGL_NO_CONTEXT)
			eglDestroyContext(edisplay, econtext);
		if (esurface != EGL_NO_SURFACE)
			eglDestroySurface(edisplay, esurface);
		eglTerminate(edisplay);
		eglReleaseThread();
	}
	memset(programs, 0, sizeof programs);
	context = NULL;
	drawable = 0;
	edisplay = EGL_NO_DISPLAY;
	econtext = EGL_NO_CONTEXT;
	esurface = EGL_NO_SURFACE;
	display = NULL;
	bufferage = 0;
}

int
render_bind(Texture *t, Pixmap pixmap, int depth)
{
	static const EGLint imageattrs[] = { EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE };
	int attrs[] = { GLX_TEXTURE_TARGET_EXT, GLX_TEXTURE_2D_EXT, GLX_TEXTURE_FORMAT_EXT, 0, None };
	PixmapConfig *pc = NULL;

	if (backend == CompositorEGL) {
		if (!(t->image = createimage(edisplay, EGL_NO_CONTEXT, EGL_NATIVE_PIXMAP_KHR,
		(EGLClientBuffer)(uintptr_t)pixmap, imageattrs)))
			return 0;
	} else {
		if (!(pc = pixmapconfig(depth)))
			return 0;
		attrs[3] = pc->format;
		if (!(t->glx = glXCreatePixmap(display, pc->config, pixmap, attrs)))
			return 0;
	}
	glGenTextures(1, &t->id);
	glBindTexture(GL_TEXTURE_2D, t->id);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	if (backend == CompositorEGL) {
		imagetexture(GL_TEXTURE_2D, t->image);
		t->yinverted = 1;
	} else {
		bindteximage(display, t->glx, GLX_FRONT_LEFT_EXT, NULL);
		t->yinverted = pc->yinverted;
	}
	t->opaque = depth != 32;
	return 1;
}

void
render_rebind(Texture *t)
{
	if (backend == CompositorEGL)
		return;
	glBindTexture(GL_TEXTURE_2D, t->id);
	releaseteximage(display, t->glx, GLX_FRONT_LEFT_EXT);
	bindteximage(display, t->glx, GLX_FRONT_LEFT_EXT, NULL);
}

void
render_unbind(Texture *t)
{
	if (!t->glx && !t->image)
		return;
	if (t->glx) {
		glBindTexture(GL_TEXTURE_2D, t->id);
		releaseteximage(display, t->glx, GLX_FRONT_LEFT_EXT);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
	glDeleteTextures(1, &t->id);
	if (t->glx)
		glXDestroyPixmap(display, t->glx);
	if (t->image)
		destroyimage(edisplay, t->image);
	memset(t, 0, sizeof *t);
}

void
render_extents(int x, int y, int w, int h, const CompositorStyle *s, int e[4])
{
	float q[4];
	int x1 = x + w, y1 = y + h;

	e[0] = x;
	e[1] = y;
	if (shadowquad(x, y, w, h, s, q)) {
		e[0] = MIN(e[0], floorf(q[0]));
		e[1] = MIN(e[1], floorf(q[1]));
		x1 = MAX(x1, ceilf(q[0] + q[2]));
		y1 = MAX(y1, ceilf(q[1] + q[3]));
	}
	if (outlinequad(x, y, w, h, s, q)) {
		e[0] = MIN(e[0], floorf(q[0]));
		e[1] = MIN(e[1], floorf(q[1]));
		x1 = MAX(x1, ceilf(q[0] + q[2]));
		y1 = MAX(y1, ceilf(q[1] + q[3]));
	}
	e[2] = x1 - e[0];
	e[3] = y1 - e[1];
}

int
render_age(void)
{
	unsigned int age = 0;
	EGLint eage = 0;

	if (!bufferage)
		return 0;
	if (backend == CompositorEGL) {
		eglQuerySurface(edisplay, esurface, EGL_BUFFER_AGE_EXT, &eage);
		return eage;
	}
	glXQueryDrawable(display, drawable, GLX_BACK_BUFFER_AGE_EXT, &age);
	return age;
}

void
render_begin(int w, int h)
{
	width = w;
	height = h;
	glViewport(0, 0, w, h);
}

void
render_clip(int x, int y, int w, int h)
{
	glScissor(x, height - y - h, w, h);
	glClear(GL_COLOR_BUFFER_BIT);
}

void
render_shadow(int x, int y, int w, int h, const CompositorStyle *s)
{
	const Shadow *sh = &s->shadow;
	float r[4], br[4], q[4], a = sh->color.a * s->opacity;
	float bx = sh->x - sh->spread, by = sh->y - sh->spread, bw = w + 2 * sh->spread, bh = h + 2 * sh->spread;
	int i;

	if (!shadowquad(x, y, w, h, s, q))
		return;
	radii(s->radius, w, h, r);
	for (i = 0; i < 4; i++)
		br[i] = spreadradius(r[i], sh->spread);
	clampradii(br, bw, bh);
	use(ProgramShadow, x, y, w, h);
	glUniform4fv(locations[ProgramShadow][UniRadius], 1, r);
	glUniform4f(locations[ProgramShadow][UniBox], bx, by, bw, bh);
	glUniform4fv(locations[ProgramShadow][UniBoxRadius], 1, br);
	glUniform1f(locations[ProgramShadow][UniSigma], sh->blur / 2);
	glUniform4f(locations[ProgramShadow][UniColor], sh->color.r * a, sh->color.g * a, sh->color.b * a, a);
	quad(q[0], q[1], q[2], q[3]);
}

void
render_outline(int x, int y, int w, int h, const CompositorStyle *s)
{
	const Outline *o = &s->outline;
	float r[4], outer[4], q[4], a = o->color.a * s->opacity, ow = w + 2 * o->width, oh = h + 2 * o->width;
	int i;

	if (!outlinequad(x, y, w, h, s, q))
		return;
	radii(s->radius, w, h, r);
	for (i = 0; i < 4; i++)
		outer[i] = spreadradius(r[i], o->width);
	clampradii(outer, ow, oh);
	use(ProgramShadow, x, y, w, h);
	glUniform4fv(locations[ProgramShadow][UniRadius], 1, r);
	glUniform4f(locations[ProgramShadow][UniBox], -o->width, -o->width, ow, oh);
	glUniform4fv(locations[ProgramShadow][UniBoxRadius], 1, outer);
	glUniform1f(locations[ProgramShadow][UniSigma], 0);
	glUniform4f(locations[ProgramShadow][UniColor], o->color.r * a, o->color.g * a, o->color.b * a, a);
	quad(q[0], q[1], q[2], q[3]);
}

void
render_window(const Texture *t, int x, int y, int w, int h, const XRectangle *rects, int nrects, int border, const CompositorStyle *s)
{
	float r[4];
	int i, x0, y0, x1, y1;

	radii(s->radius, w, h, r);
	use(ProgramWindow, x, y, w, h);
	glUniform4fv(locations[ProgramWindow][UniRadius], 1, r);
	glUniform1f(locations[ProgramWindow][UniBorder], r[0] || r[1] || r[2] || r[3] ? border : 0);
	glUniform1f(locations[ProgramWindow][UniOpacity], s->opacity);
	glUniform1i(locations[ProgramWindow][UniOpaque], t->opaque);
	glUniform1i(locations[ProgramWindow][UniFlip], !t->yinverted);
	glBindTexture(GL_TEXTURE_2D, t->id);
	if (!rects) {
		quad(x, y, w, h);
		return;
	}
	for (i = 0; i < nrects; i++) {
		x0 = MAX(rects[i].x + border, 0);
		y0 = MAX(rects[i].y + border, 0);
		x1 = MIN(rects[i].x + border + rects[i].width, w);
		y1 = MIN(rects[i].y + border + rects[i].height, h);
		if (x0 < x1 && y0 < y1)
			quad(x + x0, y + y0, x1 - x0, y1 - y0);
	}
}

void
render_end(void)
{
	if (backend == CompositorEGL)
		eglSwapBuffers(edisplay, esurface);
	else
		glXSwapBuffers(display, drawable);
}
