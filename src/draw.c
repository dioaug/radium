/* See LICENSE file for copyright and license details. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#define _USE_MATH_DEFINES
#include <math.h>

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <fontconfig/fontconfig.h>
#include <pango/pangocairo.h>
#include <pango/pangofc-fontmap.h>
#include <librsvg/rsvg.h>

#include "draw.h"
#include "util.h"

Drw *
drw_create(Display *dpy, int screen, Window root, unsigned int w, unsigned int h, Visual *visual, unsigned int depth, Colormap cmap)
{
	Drw *drw = ecalloc(1, sizeof(Drw));

	if(!drw)
		return NULL;
	drw->dpy = dpy;
	drw->screen = screen;
	drw->root = root;
	drw->w = w;
	drw->h = h;
	drw->visual = visual;
	drw->depth = depth;
	drw->cmap = cmap;

	drw->sur = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	drw->ctx = cairo_create(drw->sur);
	cairo_set_line_width(drw->ctx, 1);

	drw->sur_b = cairo_xlib_surface_create(dpy, root, visual, w, h);
	drw->ctx_b = cairo_create(drw->sur_b);
	cairo_surface_destroy(drw->sur_b);

	return drw;
}

void
drw_resize(Drw *drw, unsigned int w, unsigned int h)
{
	if(!drw)
		return;
	drw->w = w;
	drw->h = h;
}

void
drw_free(Drw *drw)
{
	cairo_surface_finish(drw->sur);
	cairo_destroy(drw->ctx);
	cairo_destroy(drw->ctx_b);
	free(drw);
}

static Clay_CornerRadius
fitradius(Clay_BoundingBox b, Clay_CornerRadius r)
{
	float max = MIN(b.width, b.height) / 2;

	r.topLeft = MAX(0, MIN(r.topLeft, max));
	r.topRight = MAX(0, MIN(r.topRight, max));
	r.bottomLeft = MAX(0, MIN(r.bottomLeft, max));
	r.bottomRight = MAX(0, MIN(r.bottomRight, max));
	return r;
}

static void
roundrectpath(cairo_t *ctx, Clay_BoundingBox b, Clay_CornerRadius r)
{
	/* shrink radii that don't fit so opposite corners never overlap */
	r = fitradius(b, r);

	/* a zero radius arc is just a line to the corner */
	cairo_new_sub_path(ctx);
	cairo_arc(ctx, b.x + b.width - r.topRight, b.y + r.topRight, r.topRight, -M_PI/2, 0);
	cairo_arc(ctx, b.x + b.width - r.bottomRight, b.y + b.height - r.bottomRight, r.bottomRight, 0, M_PI/2);
	cairo_arc(ctx, b.x + r.bottomLeft, b.y + b.height - r.bottomLeft, r.bottomLeft, M_PI/2, M_PI);
	cairo_arc(ctx, b.x + r.topLeft, b.y + r.topLeft, r.topLeft, M_PI, 3*M_PI/2);
	cairo_close_path(ctx);
}

static float
spreadradius(float r, float spread)
{
	if (r < spread)
		return r + spread * (1 + powf(r / spread - 1, 3));
	return r + spread;
}

static Clay_Color
over(Clay_Color top, Clay_Color bottom)
{
	float a = top.a + bottom.a * (1 - top.a);

	if (a <= 0)
		return (Clay_Color){0};
	return (Clay_Color){
		(top.r * top.a + bottom.r * bottom.a * (1 - top.a)) / a,
		(top.g * top.a + bottom.g * bottom.a * (1 - top.a)) / a,
		(top.b * top.a + bottom.b * bottom.a * (1 - top.a)) / a,
		a,
	};
}

static void
fillpath(cairo_t *ctx, Clay_BoundingBox b, Clay_CornerRadius r, Clay_Color c)
{
	roundrectpath(ctx, b, r);
	cairo_set_source_rgba(ctx, c.r, c.g, c.b, c.a);
	cairo_fill(ctx);
}

/* fills the box with bg_color, then draws a border of widths bw in
 * bd_color inside it and an outline around it, following the rounded corners */
void
drw_roundrect(Drw *drw, Clay_BoundingBox box, Clay_CornerRadius r, Clay_BorderWidth bw, Clay_Color bg_color, Clay_Color bd_color, Outline outline)
{
	Clay_BoundingBox inner = {
		.x = box.x + bw.left,
		.y = box.y + bw.top,
		.width = box.width - bw.left - bw.right,
		.height = box.height - bw.top - bw.bottom,
	};
	/* the inner edge runs parallel to the outer one, so its corners are
	 * tighter by the border width */
	Clay_CornerRadius ir = {
		.topLeft = MAX(0, r.topLeft - MAX(bw.top, bw.left)),
		.topRight = MAX(0, r.topRight - MAX(bw.top, bw.right)),
		.bottomLeft = MAX(0, r.bottomLeft - MAX(bw.bottom, bw.left)),
		.bottomRight = MAX(0, r.bottomRight - MAX(bw.bottom, bw.right)),
	};
	bool border = bd_color.a > 0 && (bw.left || bw.right || bw.top || bw.bottom);
	float w = outline.color.a > 0 ? MAX(outline.width, 0) : 0;
	Clay_BoundingBox outer = { box.x - w, box.y - w, box.width + 2 * w, box.height + 2 * w };
	Clay_CornerRadius orad;

	if (box.width <= 0 || box.height <= 0)
		return;

	cairo_new_path(drw->ctx);

	if (w > 0 || (border && bg_color.a > 0)) {
		r = fitradius(box, r);
		orad = (Clay_CornerRadius){
			spreadradius(r.topLeft, w), spreadradius(r.topRight, w),
			spreadradius(r.bottomLeft, w), spreadradius(r.bottomRight, w),
		};
		cairo_save(drw->ctx);
		cairo_rectangle(drw->ctx, floorf(outer.x), floorf(outer.y),
			ceilf(outer.x + outer.width) - floorf(outer.x), ceilf(outer.y + outer.height) - floorf(outer.y));
		cairo_clip(drw->ctx);
		cairo_push_group(drw->ctx);
		cairo_set_operator(drw->ctx, CAIRO_OPERATOR_SOURCE);
		if (w > 0)
			fillpath(drw->ctx, outer, fitradius(outer, orad), outline.color);
		fillpath(drw->ctx, box, r, border ? over(bd_color, bg_color) : bg_color);
		if (border && inner.width > 0 && inner.height > 0)
			fillpath(drw->ctx, inner, ir, bg_color);
		cairo_pop_group_to_source(drw->ctx);
		cairo_paint(drw->ctx);
		cairo_restore(drw->ctx);
		return;
	}

	roundrectpath(drw->ctx, box, r);

	if (bg_color.a > 0) {
		cairo_set_source_rgba(drw->ctx, bg_color.r, bg_color.g, bg_color.b, bg_color.a);
		cairo_fill_preserve(drw->ctx);
	}

	if (border) {
		/* the outer outline is still the current path; adding the inner
		 * one and filling even-odd paints only the ring between them */
		if (inner.width > 0 && inner.height > 0)
			roundrectpath(drw->ctx, inner, ir);
		cairo_save(drw->ctx);
		cairo_set_fill_rule(drw->ctx, CAIRO_FILL_RULE_EVEN_ODD);
		cairo_set_source_rgba(drw->ctx, bd_color.r, bd_color.g, bd_color.b, bd_color.a);
		cairo_fill(drw->ctx);
		cairo_restore(drw->ctx);
	}

	cairo_new_path(drw->ctx);
}

typedef struct {
	char *name;
	uint16_t weight;
	uint16_t style;
	PangoFontDescription *desc;
} FontDesc;

static const char defaultfont[] = "sans-serif bold";
static const uint16_t defaultfontsize = 8;
static FontDesc fontdescs[256];
static uint16_t nfontdescs;
static unsigned int fontfiles;

bool
drw_font_add(const char *path)
{
	const FcChar8 *p = (const FcChar8 *)path;
	bool dir = path[0] && path[strlen(path) - 1] == '/';

	if (FcFileIsDir(p) != dir)
		return false;
	if (!(dir ? FcConfigAppFontAddDir(NULL, p) : FcConfigAppFontAddFile(NULL, p)))
		return false;
	fontfiles++;
	return true;
}

void
drw_font_clear(void)
{
	FcConfigAppFontClear(NULL);
	fontfiles++;
}

static uint16_t
fontid(const char *name, uint16_t weight, uint16_t style)
{
	FontDesc *f;
	uint16_t i;

	for (i = 0; i < nfontdescs; i++) {
		f = &fontdescs[i];
		if (f->weight == weight && f->style == style && !strcmp(f->name, name))
			return i;
	}
	if (nfontdescs == LENGTH(fontdescs))
		return 0;
	f = &fontdescs[nfontdescs];
	f->name = g_strdup(name);
	f->weight = weight;
	f->style = style;
	f->desc = pango_font_description_from_string(name);
	pango_font_description_unset_fields(f->desc, PANGO_FONT_MASK_SIZE);
	if (weight)
		pango_font_description_set_weight(f->desc, weight * 100);
	if (style)
		pango_font_description_set_style(f->desc, style - 1);
	return nfontdescs++;
}

static PangoLayout *
createlayout(Drw *drw, const char *text, int len, uint16_t font, uint16_t size)
{
	PangoFontMap *map = pango_cairo_font_map_get_default();
	PangoFontDescription *desc;
	PangoLayout *layout;

	if (GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(map), "radium-fontfiles")) != fontfiles) {
		pango_fc_font_map_config_changed(PANGO_FC_FONT_MAP(map));
		g_object_set_data(G_OBJECT(map), "radium-fontfiles", GUINT_TO_POINTER(fontfiles));
	}
	desc = pango_font_description_copy_static(fontdescs[font < nfontdescs ? font : 0].desc);
	pango_font_description_set_size(desc, (size ? size : defaultfontsize) * PANGO_SCALE);
	layout = pango_cairo_create_layout(drw->ctx);
	pango_layout_set_font_description(layout, desc);
	pango_layout_set_text(layout, text, len);
	pango_font_description_free(desc);
	return layout;
}

void
drw_text(Drw *drw, int x, int y, const char *text, int len, uint16_t font, uint16_t size, Clay_Color color, int width) {
	if (text == NULL || len == 0 || *text == '\0')
        return;

	PangoLayout *layout = createlayout(drw, text, len, font, size);

	if (width > 0) {
		pango_layout_set_width(layout, width * PANGO_SCALE);
		pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
	}

    cairo_set_source_rgb(drw->ctx, color.r, color.g, color.b);
	cairo_move_to(drw->ctx, x, y);

	pango_cairo_show_layout(drw->ctx, layout);

	g_object_unref(layout);
}

void
drw_clear(Drw *drw) {
	if(!drw)
		return;
	cairo_save(drw->ctx);
	cairo_set_operator(drw->ctx, CAIRO_OPERATOR_CLEAR);
	cairo_paint(drw->ctx);
	cairo_restore(drw->ctx);
}

void
drw_map(Drw *drw, Window win, int x, int y, unsigned int w, unsigned int h) {
	if(!drw)
		return;
	cairo_xlib_surface_set_drawable(drw->sur_b, win, w, h);
	cairo_set_operator(drw->ctx_b, CAIRO_OPERATOR_SOURCE);
	cairo_set_source_surface(drw->ctx_b, drw->sur, x, y);
	cairo_paint(drw->ctx_b);
	cairo_surface_flush(drw->sur_b);
	XSync(drw->dpy, False);
}

void
drw_detach(Drw *drw, Window win)
{
	if (drw && cairo_xlib_surface_get_drawable(drw->sur_b) == win)
		cairo_xlib_surface_set_drawable(drw->sur_b, drw->root, drw->w, drw->h);
}

/* measures text in fractional pixels; callers decide how to round */
Clay_Dimensions
drw_textextents(Drw *drw, const char *text, int len, uint16_t font, uint16_t size) {
	if (text == NULL || len == 0 || *text == '\0')
        return (Clay_Dimensions){0, 0};

	PangoLayout *layout = createlayout(drw, text, len, font, size);

    int width, height;
    pango_layout_get_size(layout, &width, &height);  // in Pango units (1 Pango unit = 1/1024 of a point)

    g_object_unref(layout);

	return (Clay_Dimensions){ (float)width / PANGO_SCALE, (float)height / PANGO_SCALE };
}

Cur *
drw_cur_create(Drw *drw, int shape)
{
	Cur *cur;

	if (!drw || !(cur = ecalloc(1, sizeof(Cur))))
		return NULL;

	cur->cursor = XCreateFontCursor(drw->dpy, shape);

	return cur;
}

void
drw_cur_free(Drw *drw, Cur *cursor)
{
	if (!cursor)
		return;

	XFreeCursor(drw->dpy, cursor->cursor);
	free(cursor);
}

struct DrwSvg {
	RsvgHandle *handle;
	Clay_Dimensions size;
	float aspect;
	Clay_Color color;
	bool colored;
};

DrwSvg *
drw_svg_load(const char *source, char *err, size_t errlen)
{
	const char *markup = source + strspn(source, " \t\r\n"), *home;
	char *path = NULL;
	GError *e = NULL;
	RsvgHandle *h;
	RsvgLength lw, lh;
	RsvgRectangle vb;
	gboolean hasw, hash, hasvb;
	gdouble w, ht;
	DrwSvg *svg;

	if (*markup == '<')
		h = rsvg_handle_new_from_data((const guint8 *)markup, strlen(markup), &e);
	else {
		if (source[0] == '~' && source[1] == '/' && (home = getenv("HOME")))
			path = g_build_filename(home, source + 2, NULL);
		h = rsvg_handle_new_from_file(path ? path : source, &e);
		g_free(path);
	}
	if (!h) {
		snprintf(err, errlen, "%s", e ? e->message : "the SVG can't be loaded");
		g_clear_error(&e);
		return NULL;
	}
	rsvg_handle_set_dpi(h, 96);
	svg = ecalloc(1, sizeof(*svg));
	svg->handle = h;
	if (rsvg_handle_get_intrinsic_size_in_pixels(h, &w, &ht) && w > 0 && ht > 0)
		svg->size = (Clay_Dimensions){ w, ht };
	rsvg_handle_get_intrinsic_dimensions(h, &hasw, &lw, &hash, &lh, &hasvb, &vb);
	if (svg->size.height > 0)
		svg->aspect = svg->size.width / svg->size.height;
	else
		svg->aspect = hasvb && vb.width > 0 && vb.height > 0 ? vb.width / vb.height : 1;
	return svg;
}

void
drw_svg_free(DrwSvg *svg)
{
	if (!svg)
		return;
	g_object_unref(svg->handle);
	free(svg);
}

Clay_Dimensions
drw_svg_size(const DrwSvg *svg, uint16_t fontsize)
{
	float height = roundf((fontsize ? fontsize : defaultfontsize) * 4 / 3.0f);

	if (svg->size.height > 0)
		return svg->size;
	return (Clay_Dimensions){ roundf(height * svg->aspect), height };
}

static void
drwsvg(Drw *drw, Clay_BoundingBox box, DrwSvg *svg, Clay_Color color)
{
	RsvgRectangle viewport = { box.x, box.y, box.width, box.height };
	char css[64];

	if (!svg->colored || memcmp(&svg->color, &color, sizeof(color))) {
		snprintf(css, sizeof(css), ":root { color: #%02x%02x%02x%02x !important; }",
			(int)roundf(color.r * 255), (int)roundf(color.g * 255), (int)roundf(color.b * 255), (int)roundf(color.a * 255));
		rsvg_handle_set_stylesheet(svg->handle, (const guint8 *)css, strlen(css), NULL);
		svg->color = color;
		svg->colored = true;
	}
	rsvg_handle_render_document(svg->handle, drw->ctx, &viewport, NULL);
}

static const Clay_Color transparent = {0, 0, 0, 0};
static const Clay_BorderWidth noborder = {0};

static Drw *claydrw;

static Clay_Dimensions
claymeasuretextfunc(Clay_StringSlice text, Clay_TextElementConfig *config, void *userdata)
{
	return drw_textextents(userdata, text.chars, text.length, config->fontId, config->fontSize);
}

static void
clayerror(Clay_ErrorData err)
{
	fprintf(stderr, "radium: layout: %.*s\n", (int)err.errorText.length, err.errorText.chars);
}

void
clay_layout_init(Drw *drw)
{
	uint32_t size;

	Clay_SetMaxElementCount(512);
	size = Clay_MinMemorySize();
	Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(size, ecalloc(1, size)),
		(Clay_Dimensions){ 0, 0 }, (Clay_ErrorHandler){ clayerror, NULL });
	Clay_SetMeasureTextFunction(claymeasuretextfunc, drw);
	claydrw = drw;
	fontid(defaultfont, 0, 0);
}

typedef struct {
	uint32_t box;
	uint16_t padding;
	float offset;
} ClayFit;

static ClayFit clayfits[128];
static int nclayfits;

typedef struct {
	Clay_Color background;
	Clay_BorderElementConfig border;
	Clay_CornerRadius radius;
	Outline outline;
} ClayDecor;

static ClayDecor claydecors[128];
static int nclaydecors;

typedef struct {
	DrwSvg *svg;
	Clay_Color color;
} ClaySvg;

static ClaySvg claysvgs[128];
static int nclaysvgs;

static ClaySvg *
claysvg(void *p)
{
	if ((uintptr_t)p - (uintptr_t)claysvgs >= sizeof(claysvgs))
		return NULL;
	return p;
}

static ClayDecor *
claydecor(void *p)
{
	if ((uintptr_t)p - (uintptr_t)claydecors >= sizeof(claydecors))
		return NULL;
	return p;
}

static void
claydrawdecor(Drw *drw, Clay_BoundingBox box, const ClayDecor *d)
{
	double x1, y1, x2, y2, w = ceilf(d->outline.width);

	cairo_save(drw->ctx);
	if (w > 0) {
		cairo_clip_extents(drw->ctx, &x1, &y1, &x2, &y2);
		cairo_reset_clip(drw->ctx);
		cairo_rectangle(drw->ctx, x1 - w, y1 - w, x2 - x1 + 2 * w, y2 - y1 + 2 * w);
		cairo_clip(drw->ctx);
	}
	drw_roundrect(drw, box, d->radius, d->border.width, d->background, d->border.color, d->outline);
	cairo_restore(drw->ctx);
}

static float
claytextoffset(const Clay_RenderCommand *cmd)
{
	const ClayFit *fit = cmd->userData;

	return (uintptr_t)fit - (uintptr_t)clayfits < sizeof(clayfits) ? fit->offset : 0;
}

static int
claytextwidth(const Clay_RenderCommand *cmd, int x)
{
	const ClayFit *fit = cmd->userData;
	Clay_BoundingBox b;

	if ((uintptr_t)fit - (uintptr_t)clayfits >= sizeof(clayfits) || !fit->box)
		return 0;
	b = Clay_GetElementData((Clay_ElementId){ .id = fit->box }).boundingBox;
	if (cmd->boundingBox.x + cmd->boundingBox.width <= b.x + b.width - fit->padding + 0.01f)
		return 0;
	return MAX(roundf(b.x + b.width) - fit->padding - x, 1);
}

void
clay_layout_render(Drw *drw, Clay_RenderCommandArray cmds)
{
	for (int i = 0; i < cmds.length; i++) {
		Clay_RenderCommand *cmd = Clay_RenderCommandArray_Get(&cmds, i);
		Clay_BoundingBox b = cmd->boundingBox;
		ClaySvg *svg;
		/* snapped to whole pixels so edges stay sharp */
		Clay_BoundingBox px = {
			.x = roundf(b.x),
			.y = roundf(b.y),
			.width = roundf(b.x + b.width) - roundf(b.x),
			.height = roundf(b.y + b.height) - roundf(b.y),
		};

		switch (cmd->commandType) {
		/* Clay sends a box's fill and border as separate commands, the
		 * border after the box's children so it's drawn on top of them */
		case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
			if (!claydecor(cmd->userData))
				drw_roundrect(drw, px, cmd->renderData.rectangle.cornerRadius, noborder,
					cmd->renderData.rectangle.backgroundColor, transparent, (Outline){0});
			break;
		case CLAY_RENDER_COMMAND_TYPE_BORDER:
			if (!claydecor(cmd->userData))
				drw_roundrect(drw, px, cmd->renderData.border.cornerRadius, cmd->renderData.border.width,
					transparent, cmd->renderData.border.color, (Outline){0});
			break;
		case CLAY_RENDER_COMMAND_TYPE_CUSTOM:
			if (claydecor(cmd->renderData.custom.customData))
				claydrawdecor(drw, px, cmd->renderData.custom.customData);
			else if ((svg = claysvg(cmd->renderData.custom.customData)))
				drwsvg(drw, px, svg->svg, svg->color);
			break;
		case CLAY_RENDER_COMMAND_TYPE_TEXT: {
			Clay_TextRenderData *t = &cmd->renderData.text;

			drw_text(drw, px.x, px.y + roundf(claytextoffset(cmd)), t->stringContents.chars, t->stringContents.length,
				t->fontId, t->fontSize, t->textColor, claytextwidth(cmd, px.x));
			break;
		}
		case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START:
			cairo_save(drw->ctx);
			cairo_rectangle(drw->ctx, px.x, px.y, px.width, px.height);
			cairo_clip(drw->ctx);
			break;
		case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
			cairo_restore(drw->ctx);
			break;
		default:
			break;
		}
	}
}

Clay_String
clay_string(const char *s)
{
	return (Clay_String){ .isStaticallyAllocated = false, .length = strlen(s), .chars = s };
}

/* the pointer of the window being laid out, and the hoverable elements
 * declared so far, which become its hoverables at clay_layout_end() */
static ClayPointer *claylayoutpointer;
static ClayHoverable claynext[LENGTH(((ClayPointer *)0)->hoverables)];
static int claynnext;
static ClayClickable claynextclick[LENGTH(((ClayPointer *)0)->clickables)];
static int claynnextclick;

typedef struct {
	int32_t depth;
	int32_t element;
	const char *font;
	uint16_t size;
	uint16_t weight;
	uint16_t style;
	uint16_t verticalalign;
} Fnt;

const int32_t *clay_open_elements(int32_t *n);
uint32_t clay_open_clip(void);

static Fnt fonts[64];
static int nfonts;

static Fnt
inheritedfont(void)
{
	int32_t n;
	const int32_t *open = clay_open_elements(&n);
	const Fnt *f;

	for (; nfonts > 0; nfonts--) {
		f = &fonts[nfonts - 1];
		if (f->depth < n && open[f->depth] == f->element)
			return *f;
	}
	return (Fnt){0};
}

static bool
claycornerset(Clay_CornerRadius r)
{
	return r.topLeft > 0 || r.topRight > 0 || r.bottomLeft > 0 || r.bottomRight > 0;
}

static bool
claystateisset(const StateStyle *s)
{
	return s->set || s->backgroundColor.a > 0 || claycornerset(s->cornerRadius) || s->border.color.a > 0 || s->textColor.a > 0;
}

static void
claymerge(StateStyle *st, const StateStyle *s)
{
	if (s->set & SetBackgroundColor || s->backgroundColor.a > 0)
		st->backgroundColor = s->backgroundColor;
	if (s->set & SetCornerRadius || claycornerset(s->cornerRadius))
		st->cornerRadius = s->cornerRadius;
	if (s->set & SetBorderColor)
		st->border.color = s->border.color;
	if (s->set & SetBorderWidth)
		st->border.width = s->border.width;
	if (!(s->set & (SetBorderColor | SetBorderWidth)) && s->border.color.a > 0)
		st->border = s->border;
	if (s->set & SetTextColor || s->textColor.a > 0)
		st->textColor = s->textColor;
	if (s->set & SetPadding)
		st->padding = s->padding;
	if (s->set & SetOutlineColor)
		st->outline.color = s->outline.color;
	if (s->set & SetOutlineWidth)
		st->outline.width = s->outline.width;
	st->set |= s->set;
}

/* the pixel's center, so it's inside the boxes that cover the pixel once
 * they're snapped to whole pixels */
static Clay_Vector2
claypixel(int x, int y)
{
	return (Clay_Vector2){ x + 0.5f, y + 0.5f };
}

static bool
clayinside(Clay_Vector2 pos, Clay_BoundingBox b)
{
	return pos.x >= b.x && pos.x < b.x + b.width && pos.y >= b.y && pos.y < b.y + b.height;
}

static bool
claypointerin(const ClayPointer *p, Clay_BoundingBox b)
{
	return p->in && clayinside(p->pos, b);
}

/* whether drawing the window again would hover other elements */
static bool
clayhoverchanged(const ClayPointer *p)
{
	if (p->n > LENGTH(p->hoverables))
		return true;
	for (int i = 0; i < p->n; i++)
		if (!p->hoverables[i].selected
		&& claypointerin(p, p->hoverables[i].box) != p->hoverables[i].hovered)
			return true;
	return false;
}

/* whether the open element gets its hover style: it isn't selected and
 * the pointer is over it, going by where the last layout put it (Clay's
 * own Clay_Hovered() goes by the last layout of any window). Notes the
 * element for the next pointer event, selected or not, so it's found in
 * that layout once it isn't. */
static bool
clayhovered(const StateStyle *hover, bool selected)
{
	ClayPointer *p = claylayoutpointer;
	uint32_t id;
	bool hovered = false;
	int i;

	if (p == NULL || !claystateisset(hover))
		return false;
	id = Clay_GetOpenElementId();
	for (i = 0; i < MIN(p->n, (int)LENGTH(p->hoverables)); i++)
		if (p->hoverables[i].id == id) {
			hovered = !selected && claypointerin(p, p->hoverables[i].box);
			break;
		}
	/* noted once, though both the element and its text can ask */
	for (i = 0; i < MIN(claynnext, (int)LENGTH(claynext)); i++)
		if (claynext[i].id == id)
			return hovered;
	if (claynnext < LENGTH(claynext))
		claynext[claynnext] = (ClayHoverable){ .id = id, .clip = clay_open_clip(), .selected = selected, .hovered = hovered };
	claynnext++;
	return hovered;
}

void
clay_apply_state(const StateStyle *s, Clay_ElementDeclaration *box, Clay_TextElementConfig *text)
{
	if (box && (s->set & SetBackgroundColor || s->backgroundColor.a > 0))
		box->backgroundColor = s->backgroundColor;
	if (box && (s->set & SetCornerRadius || claycornerset(s->cornerRadius)))
		box->cornerRadius = s->cornerRadius;
	if (box && s->set & SetBorderColor)
		box->border.color = s->border.color;
	if (box && s->set & SetBorderWidth)
		box->border.width = s->border.width;
	if (box && !(s->set & (SetBorderColor | SetBorderWidth)) && s->border.color.a > 0)
		box->border = s->border;
	if (box && s->set & SetPadding)
		box->layout.padding = s->padding;
	if (text && (s->set & SetTextColor || s->textColor.a > 0))
		text->textColor = s->textColor;
}

void
clay_layout_begin(ClayPointer *p, Clay_Dimensions size)
{
	static unsigned int measuredfontfiles;

	if (measuredfontfiles != fontfiles) {
		Clay_ResetMeasureTextCache();
		measuredfontfiles = fontfiles;
	}
	Clay_UpdateScrollContainers(false, (Clay_Vector2){ 0, 0 }, 0);
	claylayoutpointer = p;
	claynnext = 0;
	claynnextclick = 0;
	nclayfits = 0;
	nclaydecors = 0;
	nclaysvgs = 0;
	nfonts = 0;
	Clay_SetLayoutDimensions(size);
	Clay_BeginLayout();
}

static Clay_BoundingBox
claybox(uint32_t id, uint32_t clip)
{
	Clay_BoundingBox b = Clay_GetElementData((Clay_ElementId){ .id = id }).boundingBox, c;
	float right, bottom;

	if (!clip)
		return b;
	c = Clay_GetElementData((Clay_ElementId){ .id = clip }).boundingBox;
	right = MIN(b.x + b.width, c.x + c.width);
	bottom = MIN(b.y + b.height, c.y + c.height);
	b.x = MAX(b.x, c.x);
	b.y = MAX(b.y, c.y);
	b.width = MAX(right - b.x, 0);
	b.height = MAX(bottom - b.y, 0);
	return b;
}

Clay_RenderCommandArray
clay_layout_end(void)
{
	Clay_RenderCommandArray cmds = Clay_EndLayout(0);
	ClayPointer *p = claylayoutpointer;

	if (p) {
		p->n = claynnext;
		for (int i = 0; i < MIN(claynnext, (int)LENGTH(claynext)); i++) {
			p->hoverables[i] = claynext[i];
			p->hoverables[i].box = claybox(claynext[i].id, claynext[i].clip);
		}
		p->nclickables = MIN(claynnextclick, (int)LENGTH(claynextclick));
		for (int i = 0; i < p->nclickables; i++) {
			p->clickables[i] = claynextclick[i];
			p->clickables[i].box = claybox(claynextclick[i].id, claynextclick[i].clip);
		}
	}
	claylayoutpointer = NULL;
	return cmds;
}

/* the base of s, with the state styles of s that apply put over it */
static StateStyle
claystate(const Style *s, int states)
{
	StateStyle st = s->base;

	if (states & ClaySubdued)
		claymerge(&st, &s->subdued);
	if (states & ClaySelected)
		claymerge(&st, &s->selected);
	if (clayhovered(&s->hover, states & ClaySelected))
		claymerge(&st, &s->hover);
	return st;
}

static bool
claybounded(Clay_SizingAxis a)
{
	return a.type == CLAY__SIZING_TYPE_FIXED || (a.type != CLAY__SIZING_TYPE_PERCENT && a.size.minMax.max > 0);
}

Clay_ElementDeclaration
clay_style(const Style *s, int states)
{
	Clay_ElementDeclaration d = {
		.layout = s->layout,
		.clip = {
			.horizontal = claybounded(s->layout.sizing.width),
			.vertical = claybounded(s->layout.sizing.height),
		},
	};
	StateStyle st = claystate(s, states);
	Fnt f = inheritedfont();
	int32_t n;
	const int32_t *open = clay_open_elements(&n);

	if ((s->font || s->fontsize || s->fontweight || s->fontstyle || s->textverticalalign) && n > 0 && nfonts < LENGTH(fonts))
		fonts[nfonts++] = (Fnt){
			.depth = n - 1,
			.element = open[n - 1],
			.font = s->font ? s->font : f.font,
			.size = s->fontsize ? s->fontsize : f.size,
			.weight = s->fontweight ? s->fontweight : f.weight,
			.style = s->fontstyle ? s->fontstyle : f.style,
			.verticalalign = s->textverticalalign ? s->textverticalalign : f.verticalalign,
		};
	clay_apply_state(&st, &d, NULL);
	if (!(st.set & SetOutlineColor))
		st.outline.color = (Clay_Color){ 0, 0, 0, 1 };
	if (((st.outline.width > 0 && st.outline.color.a > 0) || (d.border.color.a > 0 && (d.border.width.left
		|| d.border.width.right || d.border.width.top || d.border.width.bottom))) && nclaydecors < LENGTH(claydecors)) {
		claydecors[nclaydecors] = (ClayDecor){ d.backgroundColor, d.border, d.cornerRadius, st.outline };
		d.custom.customData = d.userData = &claydecors[nclaydecors++];
	}
	return d;
}

Clay_TextElementConfig
clay_text(Clay_TextElementConfig text)
{
	Fnt f = inheritedfont();

	if (!text.fontId)
		text.fontId = fontid(f.font ? f.font : defaultfont, f.weight, f.style);
	if (!text.fontSize)
		text.fontSize = f.size;
	return text;
}

Clay_TextElementConfig
clay_text_font(Clay_TextElementConfig text, const char *font, uint16_t size, uint16_t weight, uint16_t style)
{
	const FontDesc *f;

	text = clay_text(text);
	f = &fontdescs[text.fontId < nfontdescs ? text.fontId : 0];
	if (font || weight || style)
		text.fontId = fontid(font ? font : f->name, weight ? weight : f->weight, style ? style : f->style);
	if (size)
		text.fontSize = size;
	return text;
}

float
clay_text_baseline(Clay_String s, Clay_TextElementConfig text, float *height)
{
	PangoLayout *layout;
	int w, h;
	float b;

	*height = 0;
	if (!claydrw || !s.length)
		return 0;
	layout = createlayout(claydrw, s.chars, s.length, text.fontId, text.fontSize);
	b = (float)pango_layout_get_baseline(layout) / PANGO_SCALE;
	pango_layout_get_size(layout, &w, &h);
	*height = (float)h / PANGO_SCALE;
	g_object_unref(layout);
	return b;
}

Clay_TextElementConfig
clay_text_offset(Clay_TextElementConfig text, float y)
{
	ClayFit *fit = text.userData;

	if (!y || nclayfits >= LENGTH(clayfits))
		return text;
	clayfits[nclayfits] = (uintptr_t)fit - (uintptr_t)clayfits < sizeof(clayfits) ? *fit : (ClayFit){0};
	clayfits[nclayfits].offset = y;
	text.userData = &clayfits[nclayfits++];
	return text;
}

uint16_t
clay_text_verticalalign(void)
{
	return inheritedfont().verticalalign;
}

void
clay_svg(DrwSvg *svg, Clay_Dimensions size, Clay_Color color)
{
	Clay_ElementDeclaration d = {
		.layout = { .sizing = { CLAY_SIZING_FIXED(size.width), CLAY_SIZING_FIXED(size.height) } },
	};

	if (nclaysvgs < LENGTH(claysvgs)) {
		claysvgs[nclaysvgs] = (ClaySvg){ svg, color };
		d.custom.customData = &claysvgs[nclaysvgs++];
	}
	CLAY_AUTO_ID(d) {}
}

Clay_TextElementConfig
clay_text_inherit(const Style *s, Clay_TextElementConfig text, int states)
{
	StateStyle st = claystate(s, states);

	clay_apply_state(&st, NULL, &text);
	return text;
}

Clay_TextElementConfig
clay_text_style(const Style *s, Clay_TextElementConfig text, int states)
{
	StateStyle st = claystate(s, states);

	text = clay_text(text);
	clay_apply_state(&st, NULL, &text);
	if (claybounded(s->layout.sizing.width) && nclayfits < LENGTH(clayfits)) {
		clayfits[nclayfits] = (ClayFit){
			.box = Clay_GetOpenElementId(),
			.padding = st.set & SetPadding ? st.padding.right : s->layout.padding.right,
		};
		text.userData = &clayfits[nclayfits++];
	}
	return text;
}

bool
clay_pointer_move(ClayPointer *p, int x, int y)
{
	p->in = true;
	p->pos = claypixel(x, y);
	return clayhoverchanged(p);
}

bool
clay_pointer_leave(ClayPointer *p)
{
	p->in = false;
	return clayhoverchanged(p);
}

void
clay_clickable(void *data, int index)
{
	if (claylayoutpointer == NULL)
		return;
	if (claynnextclick < LENGTH(claynextclick))
		claynextclick[claynnextclick] = (ClayClickable){ .id = Clay_GetOpenElementId(), .clip = clay_open_clip(), .data = data, .index = index };
	claynnextclick++;
}

bool
clay_pointer_click(const ClayPointer *p, int x, int y, void **data, int *index)
{
	Clay_Vector2 pos = claypixel(x, y);

	/* elements are noted as they open, parents before their children, so
	 * the last one under the pointer is the innermost */
	for (int i = p->nclickables - 1; i >= 0; i--)
		if (clayinside(pos, p->clickables[i].box)) {
			*data = p->clickables[i].data;
			*index = p->clickables[i].index;
			return true;
		}
	return false;
}
