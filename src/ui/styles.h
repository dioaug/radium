#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../draw.h"

enum { ElementNone, ElementBar, ElementGroup, ElementModule, ElementItem, ElementWindow, ElementWidget };
enum { SetFont = 1 << 0, SetFontSize = 1 << 1, SetFontWeight = 1 << 2, SetFontStyle = 1 << 3, SetGap = 1 << 4,
	SetWidth = 1 << 5, SetMinWidth = 1 << 6, SetMaxWidth = 1 << 7,
	SetHeight = 1 << 8, SetMinHeight = 1 << 9, SetMaxHeight = 1 << 10, SetTextVerticalAlign = 1 << 11,
	SetAlignItems = 1 << 12, SetJustifyContent = 1 << 13 };

typedef struct {
	unsigned int set;
	const char *font;
	uint16_t fontsize;
	uint16_t fontweight;
	uint16_t fontstyle;
	uint16_t textverticalalign;
	Clay_LayoutAlignmentY alignitems;
	Clay_LayoutAlignmentX justifycontent;
	uint16_t gap;
	uint16_t width;
	uint16_t minwidth;
	uint16_t maxwidth;
	uint16_t height;
	uint16_t minheight;
	uint16_t maxheight;
	StateStyle base;
	StateStyle subdued;
	StateStyle selected;
	StateStyle hover;
} StyleProps;

typedef struct {
	int element;
	const char *side;
	const char *name;
	const char *id;
	const char *item;
} StyleSelector;

typedef struct {
	StyleSelector selector;
	StyleProps props;
} StyleRule;

void ui_styles_cleanup(void);
bool ui_styles_color(const char *s, Clay_Color *c);
Style ui_styles_get(StyleSelector target, const StyleProps *override);
const char *ui_styles_intern(const char *s);
unsigned long ui_styles_pixel(Clay_Color c);
bool ui_styles_selector(const char *s, StyleSelector *selector);
void ui_styles_settheme(const StyleRule *rules, size_t n);
