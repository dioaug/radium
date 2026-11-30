#pragma once

#include <lua.h>

int luaopen_radium_layouts(lua_State *L);
void rlua_layouts_check(lua_State *L);
void rlua_layouts_set(lua_State *L, int idx);
