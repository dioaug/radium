#pragma once

#include <lua.h>

#include "../core.h"

#define STARTUP "radium.startup" /* registry field with the functions given to on_startup() */
#define CONFIGDIR "radium.configdir"
#define KEYBINDS "radium.keybinds"
#define BOUNDKEYBINDS "radium.keybinds.bound"
#define LAYOUTS "radium.layouts"

int rlua_init(const char *config); /* NULL for ~/.config/radium/init.lua, else DEFAULTCONFIG */
int rlua_check(const char *config);
char *rlua_configpath(const char *config);
int rlua_loading(void);
lua_State *rlua_state(void);
int rlua_msghandler(lua_State *L);
void rlua_startup(void);
void rlua_keybind(const Arg *arg);
void rlua_boundkeybind(const Arg *arg);
void rlua_call(lua_State *L, int nargs);
void rlua_callref(int ref);
void rlua_unref(int ref);
void rlua_cleanup(void);
const char *rlua_where(lua_State *L);
