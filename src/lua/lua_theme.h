#pragma once

#include <lua.h>

#include "../ui/styles.h"

void rlua_theme_props(lua_State *L, int idx, StyleProps *p, const char *path, const char *at);
void rlua_theme_set(lua_State *L, int idx);
int luaopen_radium_theme(lua_State *L);
