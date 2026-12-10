#ifndef DYNAMIC_CONSOLE_DISCOVER_MATCHERS_H
#define DYNAMIC_CONSOLE_DISCOVER_MATCHERS_H

#include "../../bind/binding_status.h"
#include "../../internal/discovery/string_handler.h"
#include "../../internal/scan/xref_walk.h"
#include "../../../process.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console {

struct HandlerMatch {
	std::uint32_t handlerRva = 0;
};

bool match_map_handler_loose(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t strRva, std::uint32_t refRva,
	void* result);

bool search_map_handler_loose(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* handlerRva);

bool discover_console_string_handler(const ExeImageInfo& exe, const char* needle, dynamic::xref_walk::CommandMatchFn matchFn,
	std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L, const char* logName);

} // namespace dynamic::console

#endif