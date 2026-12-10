#pragma once

#include "lua.hpp"

#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic::console::lua_entry {

int push_fail(lua_State* L, const char* entry, const std::string& err);

int invoke_map_thiscall_0(lua_State* L, bool bound, std::uintptr_t fn, const char* entry);

int invoke_profile_thiscall_0(lua_State* L, std::uintptr_t actionFn, const char* entry);

} // namespace dynamic::console::lua_entry