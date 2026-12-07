#pragma once

#include <X11/X.h>
#include <sys/types.h>

#include "util.h"
#include "draw.h"

/* macros */
#define BUTTONMASK              (ButtonPressMask|ButtonReleaseMask)
#define CLEANMASK(mask)         (mask & ~(numlockmask|LockMask) & (ShiftMask|ControlMask|Mod1Mask|Mod2Mask|Mod3Mask|Mod4Mask|Mod5Mask))
#define INTERSECT(x,y,w,h,m)    (MAX(0, MIN((x)+(w),(m)->wx+(m)->ww) - MAX((x),(m)->wx)) \
							* MAX(0, MIN((y)+(h),(m)->wy+(m)->wh) - MAX((y),(m)->wy)))
#define ISVISIBLE(C)            ((C)->sp ? (C)->mon->sp == (C)->sp : ((C)->tags & (C)->mon->tagset[(C)->mon->seltags]) != 0)
#define ISACTIVE(C)             (ISVISIBLE(C) && (C)->sp == (C)->mon->ctx)
#define MOUSEMASK               (BUTTONMASK|PointerMotionMask)
#define WIDTH(X)                ((X)->w + 2 * (X)->bw)
#define HEIGHT(X)               ((X)->h + 2 * (X)->bw)
#define MAXTAGS                 31
#define MAXDIVIDERS             32
#define MAXSCRATCHPADS          8
#define MAXSCRATCHPADPROGRAMS   16
#define SPSLOT(I)               (MAXTAGS + 1 + (I))
#define NSLOTS                  (MAXTAGS + 1 + MAXSCRATCHPADS)
#define TAGMASK                 ((1u << ntags) - 1)
#define LAYOUT(M)               ((M)->mode ? (M)->mode : (M)->lt[(M)->sellt])
#define OPAQUE                  0xffU
#define ModKeyMask              (1 << 16)

/* enums */
enum { CurNormal, CurResizeTL, CurResizeT, CurResizeTR, CurResizeR,
	CurResizeBR, CurResizeB, CurResizeBL, CurResizeL, CurMove, CurHand, CurLast }; /* cursor */
enum { EdgeLeft = 1 << 0, EdgeRight = 1 << 1, EdgeTop = 1 << 2, EdgeBottom = 1 << 3 }; /* edges, for resizemouse() */
enum { SchemeNorm, SchemeSel, SchemeSec, SchemeSecInv }; /* color schemes */
enum { NetSupported, NetWMName, NetWMState, NetWMCheck,
	NetSystemTray, NetSystemTrayOP, NetSystemTrayOrientation, NetSystemTrayOrientationHorz, NetSystemTrayVisual,
	NetWMFullscreen, NetActiveWindow, NetWMWindowType,
	NetWMWindowTypeDialog, NetWMWindowTypeDock, NetWMWindowTypeToolbar, NetClientList, NetDesktopNames, NetDesktopViewport, NetNumberOfDesktops, NetCurrentDesktop, NetLast }; /* EWMH atoms */
enum { WMProtocols, WMDelete, WMState, WMTakeFocus, WMChangeState, WMLast }; /* default atoms */
enum { ClkTagBar, ClkClientWin, ClkClientBorder, ClkRootWin, ClkLast }; /* clicks */

typedef union {
	int i;
	unsigned int ui;
	float f;
	const void *v;
} Arg;

typedef struct {
	unsigned int click;
	unsigned int mask;
	unsigned int button;
	void (*func)(const Arg *arg);
	const Arg arg;
} Button;

typedef struct Monitor Monitor;
typedef struct Client Client;
struct Client {
	char name[256];
	float mina, maxa;
	int x, y, w, h;
	int oldx, oldy, oldw, oldh;
	int basew, baseh, incw, inch, maxw, maxh, minw, minh, hintsvalid;
	int bw, oldbw;
	int tx, ty, tw, th, laidout;
	unsigned int tags;
	unsigned int sp;
	int isfixed, isfloating, isurgent, neverfocus, oldstate, isfullscreen, isiconic, squared;
	Client *next;
	Client *snext;
	Monitor *mon;
	Window win;
	Window resizewin;
};

typedef struct {
	unsigned int mod;
	KeySym keysym;
	void (*func)(const Arg *);
	const Arg arg;
} Key;

typedef struct {
	const char *id;
	const char *name;
	const char *symbol;
	void (*arrange)(Monitor *);
	int layer;
} Layout;

typedef struct {
	float at, by;
} Divider;

typedef struct {
	Divider d[2][MAXDIVIDERS];
	unsigned int n[2];
} Dividers;

typedef struct Pertag Pertag;
struct Pertag {
	unsigned int curtag, prevtag;
	int nmasters[NSLOTS];
	float mfacts[NSLOTS];
	unsigned int sellts[NSLOTS];
	const Layout *ltidxs[NSLOTS][2];
	unsigned int modes[NSLOTS];
	int showbars[NSLOTS];
	Client *sel[NSLOTS];
	int createfconly[NSLOTS];
	Dividers dividers[NSLOTS];
};

struct Monitor {
	char ltsymbol[16];
	float mfact;
	int nmaster;
	int num;
	int by;               /* bar geometry */
	int barh;
	int mx, my, mw, mh;   /* screen size */
	int wx, wy, ww, wh;   /* window area  */
	int lx, ly, lw, lh;
	unsigned int seltags;
	unsigned int sellt;
	unsigned int sp, ctx, sptag;
	Window spoverlay;
	unsigned int tagset[2];
	int showbar;
	int createfconly;
	int topbar;
	Client *clients;
	Client *sel;
	Client *stack;
	Monitor *next;
	Window barwin;
	Client *peek[2];
	Window peekwin[2];
	ClayPointer barpointer; /* the pointer on the bar, for its hover styles */
	const Layout *lt[2];
	const Layout *mode;
	Pertag *pertag;
};

typedef struct {
	const char *rclass;
	const char *instance;
	const char *title;
	unsigned int tags;
	int isfloating;
	int monitor;
} Rule;

typedef struct {
	char *id;
	char *title;
	char *layout;
	const Layout *mode;
} Tag;

/* function declarations */
void applyconfig(Tag *old, unsigned int n);
void applyrules(Client *c);
int applysizehints(Client *c, int *x, int *y, int *w, int *h, int *bw, int interact);
void arrange(Monitor *m);
void arrangemon(Monitor *m);
void attach(Client *c);
void attachbottom(Client *c);
void attachstack(Client *c);
void buttonpress(XEvent *e);
void buttonrelease(XEvent *e);
void cleanupmon(Monitor *mon);
void clientmessage(XEvent *e);
void configure(Client *c);
void configurenotify(XEvent *e);
void configurerequest(XEvent *e);
Monitor *createmon(void);
void destroynotify(XEvent *e);
void detach(Client *c);
void detachstack(Client *c);
Monitor *dirtomon(int dir);
unsigned int edgesat(Client *c, int x, int y);
void enternotify(XEvent *e);
void expose(XEvent *e);
void focus(Client *c);
void focusin(XEvent *e);
Atom getatomprop(Client *c, Atom prop);
Key *getkeybinds(void);
int getrootptr(int *x, int *y);
long getstate(Window w);
int gettextprop(Window w, Atom atom, char *text, unsigned int size);
void grabbuttons(Client *c, int focused);
void grabkeys(void);
void keypress(XEvent *e);
void leavenotify(XEvent *e);
void manage(Window w, XWindowAttributes *wa);
void mappingnotify(XEvent *e);
void maprequest(XEvent *e);
unsigned int modmask(unsigned int mask);
void motionnotify(XEvent *e);
Client *nexttiled(Client *c);
void loadslot(Monitor *m, unsigned int slot);
void pertagdefaults(Pertag *p, unsigned int i);
void pop(Client *c);
void propertynotify(XEvent *e);
Monitor *recttomon(int x, int y, int w, int h);
void resize(Client *c, int x, int y, int w, int h, int bw, int interact);
void resizeclient(Client *c, int x, int y, int w, int h, int bw);
void resizebarwin(Monitor *m);
void resizerequest(XEvent *e);
Client *resizewintoclient(Window w);
void restack(Monitor *m);
int runbuttons(unsigned int click, const Arg *arg, unsigned int button, unsigned int state);
int sendevent(Window w, Atom proto, int m, long d0, long d1, long d2, long d3, long d4);
void sendmon(Client *c, Monitor *m);
void setborder(Client *c, int selected);
void setclientstate(Client *c, long state);
void setcurrentdesktop(void);
void setdesktopnames(void);
void setfocus(Client *c);
void setfullscreen(Client *c, int fullscreen);
void setkeybinds(Key *list);
void setmodkey(unsigned int mask);
void setnumdesktops(void);
void setrootbackground(void);
void setviewport(void);
void seturgent(Client *c, int urg);
void showhide(Client *c);
const Layout *clientlayout(Client *c);
Dividers *tagdividers(Monitor *m);

void unfocus(Client *c, int setfocus);
unsigned int unloadconfig(Tag *old);
void unmanage(Client *c, int destroyed);
void unmapnotify(XEvent *e);
void unwatchfd(int fd);
void updatecurrentdesktop(void);
void updatebarpos(Monitor *m);
void updatebars(void);
void updateborders(void);
void updateclientlist(void);
int updategeom(void);
void updatehover(void);
void updatenumlockmask(void);
void updateresizewin(Client *c);
void updatesizehints(Client *c);
void updatetitle(Client *c);
void updatewindowtype(Client *c);
void updatewmhints(Client *c);
void watchfd(int fd, void (*func)(int fd));
Client *wintoclient(Window w);
Monitor *wintomon(Window w);
int xerror(Display *dpy, XErrorEvent *ee);
int xerrordummy(Display *dpy, XErrorEvent *ee);
int xerrorstart(Display *dpy, XErrorEvent *ee);
void xinitvisual(void);

// USED IN CONFIG
void spawn(const Arg *arg);
pid_t spawnfd(const char *const argv[], int fd);
void togglebar(const Arg *arg);
void togglefloating(const Arg *arg);
void togglefullscr(const Arg *arg);
void focusdir(const Arg *arg);
void focusstack(const Arg *arg);
void placedir(const Arg *arg);
void resizedir(const Arg *arg);
void setmfact(const Arg *arg);
void incnmaster(const Arg *arg);
void zoom(const Arg *arg);
void view(const Arg *arg);
void killclient(const Arg *arg);
void setlayout(const Arg *arg);
void togglecreatefconly(const Arg *arg);
void tag(const Arg *arg);
void focusmon(const Arg *arg);
void tagmon(const Arg *arg);
void quit(const Arg *arg);
void reload(const Arg *arg);
void toggletag(const Arg *arg);
void togglemode(const Arg *arg);
void toggleview(const Arg *arg);
void viewtag(const Arg *arg);
int addtag(const char *id, const char *title, const char *layout, const Layout *mode);
void cleartags(void);
int tagindex(const char *id);
void movemouse(const Arg *arg);
void resizemouse(const Arg *arg);

// MAIN FUNCTIONS
void checkotherwm(void);
void setup(void);
void scan(void);
int run(void);
void cleanup(void);

extern Display *dpy;
extern Visual *visual;
extern int depth;
extern Colormap cmap;

// Bar drw
extern Drw *drw;
extern Cur *cursor[CurLast];

extern Monitor *mons, *selmon;
extern int resizestep;
extern int borderwidth;
extern int compositing;
extern int compositorbackend;

extern Atom netatom[NetLast];

extern Tag tags[MAXTAGS];
extern unsigned int ntags;



