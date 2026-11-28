#pragma once

#include <lua.h>

#define STARTUP "radium.startup" /* registry field with the functions given to on_startup() */
#define CONFIGDIR "radium.configdir"

void rlua_init(const char *config); /* NULL for ~/.config/radium/init.lua */
void rlua_startup(void);
void rlua_cleanup(void);
const char *rlua_where(lua_State *L);
