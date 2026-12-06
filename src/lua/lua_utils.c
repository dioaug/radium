/* See LICENSE file for copyright and license details. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <lua.h>
#include <lauxlib.h>

#include "lua.h"
#include "lua_utils.h"

#define JOBS "radium.utils.jobs"

static void
readoutput(int fd)
{
	lua_State *L = rlua_state();
	char buf[BUFSIZ];
	luaL_Buffer b;
	lua_Integer i, n;
	ssize_t len;
	int jobs, job;

	lua_getfield(L, LUA_REGISTRYINDEX, JOBS);
	jobs = lua_gettop(L);
	if (lua_rawgeti(L, jobs, fd) != LUA_TTABLE) {
		unwatchfd(fd);
		lua_settop(L, jobs - 1);
		return;
	}
	job = lua_gettop(L);
	if ((len = read(fd, buf, sizeof(buf))) > 0) {
		lua_pushlstring(L, buf, len);
		lua_rawseti(L, job, lua_rawlen(L, job) + 1);
	}
	if (len > 0 || (len < 0 && (errno == EAGAIN || errno == EINTR))) {
		lua_settop(L, jobs - 1);
		return;
	}
	unwatchfd(fd);
	close(fd);
	lua_pushnil(L);
	lua_rawseti(L, jobs, fd);
	lua_rawgeti(L, job, 1);
	luaL_buffinit(L, &b);
	n = lua_rawlen(L, job);
	for (i = 2; i <= n; i++) {
		lua_rawgeti(L, job, i);
		luaL_addvalue(&b);
	}
	luaL_pushresult(&b);
	rlua_call(L, 1);
	lua_settop(L, jobs - 1);
}

static int
utils_sh(lua_State *L)
{
	const char *argv[] = { "/bin/sh", "-c", luaL_checkstring(L, 1), NULL };
	int fds[2];

	if (lua_isnoneornil(L, 2)) {
		spawnfd(argv, -1);
		return 0;
	}
	luaL_checktype(L, 2, LUA_TFUNCTION);
	if (pipe(fds) < 0)
		return luaL_error(L, "cannot run %s: %s", argv[2], strerror(errno));
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);
	fcntl(fds[1], F_SETFD, FD_CLOEXEC);
	fcntl(fds[0], F_SETFL, O_NONBLOCK);
	spawnfd(argv, fds[1]);
	close(fds[1]);
	lua_getfield(L, LUA_REGISTRYINDEX, JOBS);
	lua_createtable(L, 1, 0);
	lua_pushvalue(L, 2);
	lua_rawseti(L, -2, 1);
	lua_rawseti(L, -2, fds[0]);
	lua_pop(L, 1);
	watchfd(fds[0], readoutput);
	return 0;
}

void
rlua_utils_cleanup(lua_State *L)
{
	if (lua_getfield(L, LUA_REGISTRYINDEX, JOBS) == LUA_TTABLE) {
		lua_pushnil(L);
		while (lua_next(L, -2)) {
			lua_pop(L, 1);
			unwatchfd(lua_tointeger(L, -1));
			close(lua_tointeger(L, -1));
		}
	}
	lua_pop(L, 1);
}

static int
richtext_escape(lua_State *L)
{
	luaL_gsub(L, luaL_checkstring(L, 1), "<", "<<");
	return 1;
}

int
luaopen_radium_utils(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{ "sh", utils_sh },
		{ NULL, NULL }
	};
	static const luaL_Reg richtext[] = {
		{ "escape", richtext_escape },
		{ NULL, NULL }
	};

	lua_newtable(L);
	lua_setfield(L, LUA_REGISTRYINDEX, JOBS);
	luaL_newlib(L, funcs);
	luaL_newlib(L, richtext);
	lua_setfield(L, -2, "richtext");
	return 1;
}
