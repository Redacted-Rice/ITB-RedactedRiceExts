#pragma once

#include "../binding_status.h"
#include "../../process.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_rich {

bool discover(const ExeImageInfo& exe, std::uintptr_t& outResourcesFn, std::uintptr_t& outReputationFn,
	DiscoveryError& err, lua_State* L = nullptr);

int invoke(lua_State* L);

int invoke_resources(lua_State* L);

int invoke_reputation(lua_State* L);

} // namespace dynamic::console::command_rich