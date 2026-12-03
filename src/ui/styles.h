#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../draw.h"

enum { ElementNone, ElementBar, ElementGroup, ElementModule, ElementItem };
enum { SetFont = 1 << 0, SetFontSize = 1 << 1, SetFontWeight = 1 << 2, SetFontStyle = 1 << 3, SetGap = 1 << 4 };

typedef struct {
	unsigned int set;
	const char *font;
	uint16_t fontsize;
	uint16_t fontweight;
	uint16_t fontstyle;
	uint16_t gap;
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
bool ui_styles_selector(const char *s, StyleSelector *selector);
void ui_styles_settheme(const StyleRule *rules, size_t n);
