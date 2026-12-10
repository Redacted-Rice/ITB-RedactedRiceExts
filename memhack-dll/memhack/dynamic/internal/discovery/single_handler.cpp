#include "stdafx.h"
#include "single_handler.h"
#include "../../../process.h"
#include "../../../log.h"

#include <string>

namespace dynamic::discovery {

void discover_single_handler(bool& bound, std::uintptr_t& fn, dynamic::BindingReport& report, lua_State* L,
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

void log_handler_site(lua_State* L, bool bound, std::uintptr_t fn, const char* logPrefix) {
	if (!L || !bound) {
		return;
	}
	log(L, std::string(logPrefix) + std::to_string(fn));
}

} // namespace dynamic::discovery