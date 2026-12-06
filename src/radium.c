/* See LICENSE file for copyright and license details. */
 
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <stdlib.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include "core.h"
#include "hotreload.h"
#include "scratchpads.h"
#include "ui/bar/bar.h"
#include "ui/errors.h"
#include "lua/lua.h"

static void
reloadconfig(const char *config)
{
	static int checkerror = -1;
	Tag old[MAXTAGS];
	unsigned int i, n;

	ui_bar_hold(1);
	ui_errors_hold(1);
	ui_errors_remove(checkerror);
	checkerror = -1;
	if (!rlua_check(config)) {
		checkerror = ui_errors_count() - 1;
		ui_errors_hold(0);
		ui_bar_hold(0);
		return;
	}
	n = unloadconfig(old);
	rlua_cleanup();
	if (!rlua_init(config)) {
		if (!ntags)
			for (i = 0; i < n; i++)
				addtag(old[i].id, old[i].title, old[i].layout, old[i].mode);
		restorescratchpads();
	}
	applyconfig(old, n);
}

int
main(int argc, char *argv[])
{
	const char *config = NULL;
	char *path;

	XInitThreads();
	if (argc == 2 && !strcmp("-v", argv[1]))
		die("radium-"VERSION);
	else if (argc == 3 && !strcmp("-c", argv[1]))
		config = argv[2];
	else if (argc != 1)
		die("usage: radium [-v] [-c config]");
	if (!setlocale(LC_CTYPE, "") || !XSupportsLocale())
		fputs("warning: no locale support\n", stderr);
	if (!(dpy = XOpenDisplay(NULL)))
		die("radium: cannot open display");
	checkotherwm();
	rlua_init(config);
	setup();
#ifdef __OpenBSD__
	if (pledge("stdio rpath proc exec", NULL) == -1)
		die("pledge");
#endif /* __OpenBSD__ */
	scan();
	rlua_startup();
	if (ui_errors_count())
		ui_errors_toggle(selmon);
	path = rlua_configpath(config);
	hotreload_setup(path);
	free(path);
	while (run())
		reloadconfig(config);
	cleanup();
	rlua_cleanup();
	XCloseDisplay(dpy);
	return EXIT_SUCCESS;
}