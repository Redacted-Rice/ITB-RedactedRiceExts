#ifndef DYNAMIC_COMMON_GAME_PROFILE_GETTER_H
#define DYNAMIC_COMMON_GAME_PROFILE_GETTER_H

#include "../binding_status.h"

#include <cstdint>

struct lua_State;

// Profile in Lua is a table not a userdata object. We have to search
// and bind the C++ object
namespace dynamic::common::game_profile_getter {

void reset();

void bind(dynamic::BindingReport& report, lua_State* L = nullptr);

bool is_bound();

std::uintptr_t fn();

void log_bound_sites(lua_State* L);

} // namespace dynamic::common::game_profile_getter

#endif