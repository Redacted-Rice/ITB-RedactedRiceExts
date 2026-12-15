#include "stdafx.h"
#include "discover_helpers.h"
#include "branch_scan.h"
#include "../console.h"
#include "../../exe_scan.h"
#include "../../../log.h"
#include "../../../process.h"

#include <sstream>
#include <string>

namespace dynamic::console::utils {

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

bool discover_string_handler(const ExeImageInfo& exe, const char* needle, dynamic::xref_walk::CommandMatchFn matchFn,
	std::uintptr_t& outFnVa, DiscoveryError& err, lua_State* L, const char* logName) {
	outFnVa = 0;
	HandlerMatch match{};
	if (!dynamic::xref_walk::walk_string_command(exe, needle, matchFn, &match, err)) {
		err.detail = std::string(needle) + " " + err.detail;
		return false;
	}
	outFnVa = exe_rva_to_va(exe, match.handlerRva);
	std::ostringstream detail;
	detail << "handlerRva=0x" << std::hex << match.handlerRva;
	log_discovered_command(L, logName, detail.str());
	return true;
}

void bind_single_handler(bool& bound, std::uintptr_t& fn, dynamic::BindingReport& report, lua_State* L,
	const char* failureKey, DiscoverFn discover) {
	if (bound) {
		return;
	}
	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure(failureKey, DiscoveryStage::Exe, "no_process");
		return;
	}
	DiscoveryError err{};
	if (!discover(image, fn, err, L)) {
		report.add_failure(failureKey, err.stage, err.code, err.detail);
		return;
	}
	bound = true;
}

void log_bound_handler(lua_State* L, bool bound, std::uintptr_t fn, const char* logPrefix) {
	if (!L || !bound) {
		return;
	}
	log(L, std::string(logPrefix) + std::to_string(fn));
}

} // namespace dynamic::console::utils
