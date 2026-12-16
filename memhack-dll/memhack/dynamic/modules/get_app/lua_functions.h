#ifndef DYNAMIC_GET_APP_LUA_FUNCTIONS_H
#define DYNAMIC_GET_APP_LUA_FUNCTIONS_H

#include "lua.hpp"

namespace dynamic::get_app {

void add_lua_functions(lua_State* L);

} // namespace dynamic::get_app

#endif