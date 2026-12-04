#pragma once

#include "../binding_status.h"
#include "../../process.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_ach {

bool discover(const ExeImageInfo& exe, std::uintptr_t& outAddFn, std::uintptr_t& outSyncFn, DiscoveryError& err,
	lua_State* L = nullptr);

int invoke(lua_State* L);

} // namespace dynamic::console::command_ach