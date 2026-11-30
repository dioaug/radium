/* See LICENSE file for copyright and license details. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

#include "hotreload.h"
#include "util.h"

typedef struct {
	int wd;
	char *path;
} Dir;

static int watchfd = -1;
static char *watchname;
static Dir dirs[64];
static int ndirs;

static Dir *
dirbywd(int wd)
{
	for (int i = 0; i < ndirs; i++)
		if (dirs[i].wd == wd)
			return &dirs[i];
	return NULL;
}

static char *
joinpath(const char *dir, const char *name)
{
	size_t n = strlen(dir) + strlen(name) + 2;
	char *path = ecalloc(n, 1);

	snprintf(path, n, "%s/%s", dir, name);
	return path;
}

static void
watchdir(const char *path)
{
	struct dirent *e;
	struct stat st;
	DIR *d;
	Dir *w;
	char *sub;
	int wd;

	if (ndirs == LENGTH(dirs)
	|| (wd = inotify_add_watch(watchfd, path, IN_CLOSE_WRITE | IN_MOVED_TO | IN_CREATE | IN_ONLYDIR)) < 0)
		return;
	if ((w = dirbywd(wd))) {
		free(w->path);
		w->path = estrdup(path);
		return;
	}
	dirs[ndirs++] = (Dir){ wd, estrdup(path) };
	if (!(d = opendir(path)))
		return;
	while ((e = readdir(d))) {
		if (e->d_name[0] == '.')
			continue;
		sub = joinpath(path, e->d_name);
		if (!lstat(sub, &st) && S_ISDIR(st.st_mode))
			watchdir(sub);
		free(sub);
	}
	closedir(d);
}

static void
unwatch(int wd)
{
	Dir *d = dirbywd(wd);

	if (!d)
		return;
	free(d->path);
	*d = dirs[--ndirs];
}

static int
isconfig(const char *name)
{
	size_t n = strlen(name);

	return !strcmp(name, watchname) || (name[0] != '.' && n > 4 && !strcmp(name + n - 4, ".lua"));
}

void
hotreload_setup(const char *path)
{
	char *file, *slash;

	if (!path || (!(file = realpath(path, NULL)) && !(file = strdup(path))))
		return;
	watchname = file;
	if ((slash = strrchr(file, '/'))) {
		*slash = '\0';
		watchname = slash + 1;
	}
	if ((watchfd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC)) < 0)
		return;
	watchdir(slash ? file : ".");
	if (!ndirs) {
		close(watchfd);
		watchfd = -1;
	}
}

int
hotreload_fd(void)
{
	return watchfd;
}

int
hotreload_saved(void)
{
	char buf[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
	const struct inotify_event *ev;
	char *p, *sub;
	ssize_t n;
	int saved = 0;
	Dir *d;

	while ((n = read(watchfd, buf, sizeof(buf))) > 0)
		for (p = buf; p < buf + n; p += sizeof(*ev) + ev->len) {
			ev = (const struct inotify_event *)p;
			if (ev->mask & IN_IGNORED)
				unwatch(ev->wd);
			else if (!ev->len)
				continue;
			else if (ev->mask & IN_ISDIR) {
				if (ev->name[0] != '.' && (d = dirbywd(ev->wd))) {
					sub = joinpath(d->path, ev->name);
					watchdir(sub);
					free(sub);
				}
			} else if (ev->mask & (IN_CLOSE_WRITE | IN_MOVED_TO) && isconfig(ev->name))
				saved = 1;
		}
	return saved;
}
