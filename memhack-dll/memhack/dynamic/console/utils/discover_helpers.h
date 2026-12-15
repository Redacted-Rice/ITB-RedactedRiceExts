#ifndef DYNAMIC_CONSOLE_UTILS_DISCOVER_HELPERS_H
#define DYNAMIC_CONSOLE_UTILS_DISCOVER_HELPERS_H

#include "../../binding_status.h"
#include "../../xref_walk.h"
#include "../../../process.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::utils {

struct HandlerMatch {
	std::uint32_t handlerRva = 0;
};

bool match_map_handler_loose(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t strRva, std::uint32_t refRva,
	void* result);

bool discover_string_handler(const ExeImageInfo& exe, const char* needle, dynamic::xref_walk::CommandMatchFn matchFn,
	std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L, const char* logName);

using DiscoverFn = bool (*)(const ExeImageInfo& exe, std::uintptr_t& outFn, DiscoveryError& err, lua_State* L);

void bind_single_handler(bool& bound, std::uintptr_t& fn, dynamic::BindingReport& report, lua_State* L,
	const char* failureKey, DiscoverFn discover);

void log_bound_handler(lua_State* L, bool bound, std::uintptr_t fn, const char* logPrefix);

} // namespace dynamic::console::utils

#endif
