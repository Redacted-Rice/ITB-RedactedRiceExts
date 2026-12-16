#include "stdafx.h"
#include "matchers.h"
#include "console.h"
#include "../../internal/scan/branch_scan.h"

#include <vector>

namespace dynamic::console {

bool match_map_handler_loose(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	auto* out = static_cast<HandlerMatch*>(result);
	std::uint32_t handlerRva = 0;
	if (!search_map_handler_loose(*ctx.exe, refRva, &handlerRva)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool search_map_handler_loose(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* handlerRva) {
	if (!handlerRva) {
		return false;
	}
	std::vector<std::uint32_t> seh;
	if (!dynamic::scan::collect_seh_callees_in_window(exe, pushRefRva, 0x220u, &seh) || seh.size() < 2) {
		return false;
	}
	// First SEH is the token compare helper
	// Second is the map action
	*handlerRva = seh[1];
	return true;
}

bool discover_console_string_handler(const ExeImageInfo& exe, const char* needle, dynamic::xref_walk::CommandMatchFn matchFn,
	std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L, const char* logName) {
	return dynamic::discovery::discover_string_handler(exe, needle, matchFn, outFnVa, err, L, logName,
		log_discovered_command);
}

} // namespace dynamic::console