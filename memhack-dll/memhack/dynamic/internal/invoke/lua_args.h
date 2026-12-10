#ifndef DYNAMIC_LUA_ARGS_H
#define DYNAMIC_LUA_ARGS_H

#include "lua.hpp"

#include <string>

namespace dynamic::lua_args {

// Printable ASCII name, 1..120 chars (stack index).
bool checked_name(lua_State* L, int index, const char** out, std::string& err);

} // namespace dynamic::lua_args

#endif