#pragma once

/* See LICENSE file for copyright and license details. */

#include "core.h"

#define MODKEY ModKeyMask

extern const unsigned int borderpx;
extern const unsigned long normbordercolor;
extern const unsigned long selbordercolor;
extern const unsigned long hoverbordercolor;
extern const unsigned int gappx;
extern const unsigned int snap;
extern const unsigned int resizepx;
extern const int showbar;
extern const int topbar;
extern const int titlemaxlength;
extern const int focusonwheel;
extern const unsigned int defaultmodkey;

extern const char *defaulttags[];
extern const unsigned int ndefaulttags;

extern const Rule rules[];
extern const unsigned int nrules;

extern const float mfact;
extern const int nmaster;
extern const int resizehints;
extern const int lockfullscreen;
extern const float carouselfact;
extern const float carouselscale;
extern const unsigned int carouselgap;
extern const int defaultresizestep;

extern const Layout layouts[];
extern const unsigned int nlayouts;

extern const Layout modes[];
extern const unsigned int nmodes;

extern const Key defaultkeybinds[];
extern const unsigned int ndefaultkeybinds;
