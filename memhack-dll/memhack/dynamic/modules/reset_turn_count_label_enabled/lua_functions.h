#ifndef DYNAMIC_RESET_TURN_COUNT_LABEL_ENABLED_LUA_FUNCTIONS_H
#define DYNAMIC_RESET_TURN_COUNT_LABEL_ENABLED_LUA_FUNCTIONS_H

struct lua_State;

namespace dynamic::reset_turn_count_label_enabled {

void add_lua_functions(lua_State* L);

} // namespace dynamic::reset_turn_count_label_enabled

#endif