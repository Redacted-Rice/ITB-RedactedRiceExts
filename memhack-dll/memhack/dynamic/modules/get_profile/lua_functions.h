#ifndef DYNAMIC_GET_PROFILE_LUA_FUNCTIONS_H
#define DYNAMIC_GET_PROFILE_LUA_FUNCTIONS_H

#include "lua.hpp"

namespace dynamic::get_profile {

void add_lua_functions(lua_State* L);

} // namespace dynamic::get_profile

#endif