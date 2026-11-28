#pragma once

#include <lua.h>

int luaopen_radium_bar(lua_State *L);
void rlua_bar_set(lua_State *L, int idx);
