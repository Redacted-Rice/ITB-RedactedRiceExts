#ifndef DYNAMIC_DISCOVERY_SINGLE_HANDLER_H
#define DYNAMIC_DISCOVERY_SINGLE_HANDLER_H

#include "../../bind/binding_status.h"

#include <cstdint>

struct lua_State;

struct ExeImageInfo;

namespace dynamic::discovery {

using DiscoverFn = bool (*)(const ExeImageInfo& exe, std::uintptr_t& outFn, DiscoveryError& err, lua_State* L);

void discover_single_handler(bool& bound, std::uintptr_t& fn, dynamic::BindingReport& report, lua_State* L,
	const char* failureKey, DiscoverFn discover);

void log_handler_site(lua_State* L, bool bound, std::uintptr_t fn, const char* logPrefix);

} // namespace dynamic::discovery

#endif