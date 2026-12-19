#ifndef DYNAMIC_DISCOVERY_STRING_HANDLER_H
#define DYNAMIC_DISCOVERY_STRING_HANDLER_H

#include "../../bind/binding_status.h"
#include "../scan/xref_walk.h"
#include "../../../process.h"

#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic::discovery {

using DiscoverLogFn = void (*)(lua_State* L, const char* label, const std::string& detail);

bool discover_string_handler(const ExeImageInfo& exe, const char* needle, dynamic::xref_walk::CommandMatchFn matchFn,
	std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L, const char* logLabel, DiscoverLogFn logFn);

} // namespace dynamic::discovery

#endif