#ifndef DYNAMIC_COMMON_LUA_FUNCTIONS_H
#define DYNAMIC_COMMON_LUA_FUNCTIONS_H

struct lua_State;

namespace dynamic::common {

void log_bound_sites(lua_State* L);

void add_lua_functions(lua_State* L);

} // namespace dynamic::common

#endif