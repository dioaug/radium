#pragma once

#include <lua.h>

#include "../ui/bar/widgets.h"

Widget *rlua_widget(lua_State *L, int idx, const char *path, const char *at);
