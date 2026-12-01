#pragma once

#include <lua.h>

int luaopen_radium_keybinds(lua_State *L);
void rlua_keybinds_check(void);
void rlua_keybinds_modkey(lua_State *L);
void rlua_keybinds_set(lua_State *L, int idx);
