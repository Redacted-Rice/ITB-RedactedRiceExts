#include "stdafx.h"
#include "console.h"
#include "command_explore.h"
#include "command_rich.h"
#include "command_ach.h"
#include "../common/game_profile_getter.h"
#include "../../log.h"
#include "../../process.h"

#include <sstream>

namespace dynamic::console {

namespace {

struct Context {
	Sites sites{};
	bool bound = false;
};

Context g_context{};

bool any_sites(const Sites& sites) {
	return sites.exploreHandlerFn != 0 || sites.richResourcesFn != 0 || sites.richReputationFn != 0
		|| sites.achAddFn != 0 || sites.achSyncFn != 0;
}

} // namespace

void bind(dynamic::BindingReport& report, lua_State* L) {
	if (g_context.bound) {
		return;
	}

	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure("console", DiscoveryStage::Exe, "no_process");
		return;
	}

	Sites sites{};

	DiscoveryError exploreErr{};
	if (!command_explore::discover(image, sites.exploreHandlerFn, exploreErr, L)) {
		report.add_failure("console_explore", exploreErr.stage, exploreErr.code, exploreErr.detail);
	}

	DiscoveryError richErr{};
	if (!command_rich::discover(image, sites.richResourcesFn, sites.richReputationFn, richErr, L)) {
		report.add_failure("console_rich", richErr.stage, richErr.code, richErr.detail);
	}

	DiscoveryError achErr{};
	if (!command_ach::discover(image, sites.achAddFn, sites.achSyncFn, achErr, L)) {
		report.add_failure("console_ach", achErr.stage, achErr.code, achErr.detail);
	}

	if (!any_sites(sites)) {
		return;
	}

	g_context.sites = sites;
	g_context.bound = true;
}

bool is_bound() {
	return g_context.bound;
}

const Sites* sites() {
	return g_context.bound ? &g_context.sites : nullptr;
}

void log_bound_sites(lua_State* L) {
	const Sites* bound = sites();
	if (!bound || !L) {
		return;
	}
	std::ostringstream msg;
	msg << "[Console] bound explore=" << bound->exploreHandlerFn << " rich0=" << bound->richResourcesFn
	    << " rich1=" << bound->richReputationFn << " ach0=" << bound->achAddFn << " ach1=" << bound->achSyncFn
	    << " profileGetter=" << dynamic::common::game_profile_getter::fn();
	log(L, msg.str());
}

void log_discovered_command(lua_State* L, const char* command, const std::string& detail) {
	if (!L || detail.empty()) {
		return;
	}
	log(L, std::string("[Console] ") + command + " discovered (" + detail + ")");
}

} // namespace dynamic::console