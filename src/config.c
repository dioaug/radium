/* See LICENSE file for copyright and license details. */

#include <X11/XF86keysym.h>
#include <X11/Xutil.h>
#include "config.h"
#include "layouts.h"

/* appearance */
const unsigned int borderpx  = 2;
const unsigned long normbordercolor  = 0xff333333;
const unsigned long hoverbordercolor = 0xff444444;
const unsigned long selbordercolor   = 0xff90ff40;
const unsigned int gappx     = 10;       /* gap pixel between windows */
const unsigned int snap      = 4;        /* snap pixel */
const unsigned int resizepx  = 6;        /* how far out from the border floating windows can be resized */
const int showbar            = 1;        /* 0 means no bar */
const int topbar             = 1;        /* 0 means bottom bar */
const int titlemaxlength     = 60;
const int focusonwheel       = 0;
const unsigned int defaultmodkey = Mod4Mask;

/* tagging */
const char *defaulttags[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9" }; /* used when the config creates no tags */
const unsigned int ndefaulttags = LENGTH(defaulttags);

/* compile-time check if all tags fit into an unsigned int bit array. */
struct NumTags { char limitexceeded[LENGTH(defaulttags) > MAXTAGS ? -1 : 1]; };

const Rule rules[] = {
	/* xprop(1):
	 *	WM_CLASS(STRING) = instance, class
	 *	WM_NAME(STRING) = title
	 */
	/* class      instance    title       tags mask     isfloating   monitor */
	{ "Gimp",     NULL,       NULL,       0,            1,           -1 },
	{ "Firefox",  NULL,       NULL,       1 << 8,       0,           -1 },
};
const unsigned int nrules = LENGTH(rules);

/* layout(s) */
const float mfact     = 0.50; /* factor of master area size [0.05..0.95] */
const int nmaster     = 1;    /* number of clients in master area */
const int resizehints = 1;    /* 1 means respect size hints in tiled resizals */
const int lockfullscreen = 1; /* 1 will force focus on the fullscreen window */
const float carouselfact  = 0.80; /* width of the selected window in carousel mode [0.05..0.95] */
const float carouselscale = 0.80; /* size of the windows on its sides, relative to it */
const unsigned int carouselgap = 40; /* space between the windows in carousel mode, gappx if it's bigger */
const int defaultresizestep = 50;

const Layout layouts[] = {
	/* id         name          symbol    arrange function */
	{ "spiral",   "Spiral",     "",       spiral },    /* first entry is default */
	{ "floating", "Floating",   "",       NULL },    /* no layout function means floating behavior */
};
const unsigned int nlayouts = LENGTH(layouts);

const Layout modes[] = {
	/* id          name          symbol    arrange function   layer */
	{ "maximized", "Maximized",  "",       maximized,         0 },
	{ "carousel",  "Carousel",   "",       carousel,          1 },
};
const unsigned int nmodes = LENGTH(modes);

/* key definitions */
#define TAGKEYS(KEY,TAG) \
	{ MODKEY,                       KEY,      view,           {.ui = 1 << TAG} }, \
	{ MODKEY|ControlMask,           KEY,      toggleview,     {.ui = 1 << TAG} }, \
	{ MODKEY|ShiftMask,             KEY,      tag,            {.ui = 1 << TAG} }, \
	{ MODKEY|ControlMask|ShiftMask, KEY,      toggletag,      {.ui = 1 << TAG} },

/* commands */
static const char *termcmd[]  = { "alacritty", NULL };

const Key defaultkeybinds[] = {
	/* modifier                     key        function        argument */
	{ MODKEY,                       XK_Return, spawn,          {.v = termcmd } },
	{ MODKEY,                       XK_b,      togglebar,      {0} },

	{ MODKEY,                       XK_Left,   focusdir,       {.i = 0 } }, // left
	{ MODKEY,                       XK_Right,  focusdir,       {.i = 1 } }, // right
	{ MODKEY,                       XK_Up,     focusdir,       {.i = 2 } }, // up
	{ MODKEY,                       XK_Down,   focusdir,       {.i = 3 } }, // down

	{ MODKEY|ShiftMask,             XK_Left,   placedir,       {.i = 0 } }, // left
	{ MODKEY|ShiftMask,             XK_Right,  placedir,       {.i = 1 } }, // right
	{ MODKEY|ShiftMask,             XK_Up,     placedir,       {.i = 2 } }, // up
	{ MODKEY|ShiftMask,             XK_Down,   placedir,       {.i = 3 } }, // down

	{ MODKEY|ControlMask,           XK_h,      resizedir,      {.i = 0 } }, // left
	{ MODKEY|ControlMask,           XK_l,      resizedir,      {.i = 1 } }, // right
	{ MODKEY|ControlMask,           XK_k,      resizedir,      {.i = 2 } }, // up
	{ MODKEY|ControlMask,           XK_j,      resizedir,      {.i = 3 } }, // down

	{ MODKEY,                       XK_i,      incnmaster,     {.i = +1 } },
	{ MODKEY,                       XK_p,      incnmaster,     {.i = -1 } },
	{ MODKEY|ShiftMask,             XK_Return, zoom,           {0} },
	{ MODKEY,                       XK_v,      view,           {0} },
	{ MODKEY|ShiftMask,             XK_q,      killclient,     {0} },
	{ MODKEY,                       XK_t,      setlayout,      {.v = &layouts[0]} },
	//{ MODKEY,                       XK_f,      togglefullscr,  {0} },
	{ MODKEY,                       XK_f,      togglecreatefconly,  {0} },
	{ MODKEY,                       XK_m,      togglemode,     {.v = &modes[0]} },
	{ MODKEY,                       XK_space,  togglefloating, {0} },
	{ MODKEY,                       XK_0,      view,           {.ui = (unsigned int)~0 } },
	{ MODKEY|ShiftMask,             XK_0,      tag,            {.ui = (unsigned int)~0 } },
	{ MODKEY,                       XK_comma,  focusmon,       {.i = -1 } },
	{ MODKEY,                       XK_period, focusmon,       {.i = +1 } },
	{ MODKEY|ShiftMask,             XK_comma,  tagmon,         {.i = -1 } },
	{ MODKEY|ShiftMask,             XK_period, tagmon,         {.i = +1 } },
	TAGKEYS(                        XK_1,                      0)
	TAGKEYS(                        XK_2,                      1)
	TAGKEYS(                        XK_3,                      2)
	TAGKEYS(                        XK_4,                      3)
	TAGKEYS(                        XK_5,                      4)
	TAGKEYS(                        XK_6,                      5)
	TAGKEYS(                        XK_7,                      6)
	TAGKEYS(                        XK_8,                      7)
	TAGKEYS(                        XK_9,                      8)
	{ MODKEY|ShiftMask,             XK_r,      reload,         {0} },
	{ MODKEY|ShiftMask,             XK_e,      quit,           {0} },
};
const unsigned int ndefaultkeybinds = LENGTH(defaultkeybinds);
