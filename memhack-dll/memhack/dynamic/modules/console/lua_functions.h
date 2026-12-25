#ifndef DYNAMIC_CONSOLE_LUA_FUNCTIONS_H
#define DYNAMIC_CONSOLE_LUA_FUNCTIONS_H

struct lua_State;

namespace dynamic::console {

void add_lua_functions(lua_State* L);

} // namespace dynamic::console

#endif