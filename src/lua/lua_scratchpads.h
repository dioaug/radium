#pragma once

#include <lua.h>

int luaopen_radium_scratchpads(lua_State *L);
void rlua_scratchpads_check(void);
void rlua_scratchpads_set(lua_State *L, int idx);
