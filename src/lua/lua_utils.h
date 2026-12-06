#pragma once

#include <lua.h>

int luaopen_radium_utils(lua_State *L);
void rlua_utils_cleanup(lua_State *L);
