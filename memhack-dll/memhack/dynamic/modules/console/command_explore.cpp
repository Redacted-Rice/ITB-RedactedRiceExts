#include "stdafx.h"
#include "command_explore.h"
#include "../common/layout.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "console_branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../internal/scan/exe_scan.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../internal/scan/xref_walk.h"
#include "../../../safememory.h"

#include <cstring>
#include <sstream>
#include <vector>

namespace dynamic::console::command_explore {

namespace {

constexpr std::uint32_t kRefNearCallSpan = 0x220u;
constexpr std::uint32_t kAdjacentCallSiteMaxGap = 0x80u;
constexpr std::uint32_t kHandlerIslandVectorScanSpan = 0x600u;

// Explore handler touches ExploreMap island vector begin/end (object offsets in layout.h).
bool search_island_vector_offsets(const ExeImageInfo& exe, std::uint32_t fnRva, std::uint32_t fnSpan) {
	RvaRange fnBody{};
	if (!clip_text_span(exe, fnRva, fnSpan, &fnBody)) {
		return false;
	}
	return dynamic::scan::range_contains_disp32(exe, fnBody, kExploreMapIslandVectorBeginDisp)
	       && dynamic::scan::range_contains_disp32(exe, fnBody, kExploreMapIslandVectorEndDisp);
}

bool search_handler_from_ref(const ExeImageInfo& exe, std::uint32_t refRva, std::uint32_t* handlerRva) {
	std::vector<dynamic::scan::NearCallSite> sites;
	if (!text_span_collect_near_calls(exe, refRva, kRefNearCallSpan, &sites)) {
		return false;
	}

	for (std::size_t i = 0; i + 1 < sites.size(); ++i) {
		const std::uint32_t t1 = sites[i].targetRva;
		const std::uint32_t t2 = sites[i + 1].targetRva;
		if (sites[i + 1].siteRva > sites[i].siteRva + kAdjacentCallSiteMaxGap) {
			continue;
		}
		if (!exe_match_seh_routine(exe, t1) || !exe_match_seh_routine(exe, t2)) {
			continue;
		}
		if (!search_island_vector_offsets(exe, t2, kHandlerIslandVectorScanSpan)) {
			continue;
		}
		*handlerRva = t2;
		return true;
	}

	bool sawToken = false;
	for (const dynamic::scan::NearCallSite& site : sites) {
		if (!exe_match_seh_routine(exe, site.targetRva)) {
			continue;
		}
		if (!sawToken) {
			sawToken = true;
			continue;
		}
		if (!search_island_vector_offsets(exe, site.targetRva, kHandlerIslandVectorScanSpan)) {
			continue;
		}
		*handlerRva = site.targetRva;
		return true;
	}
	return false;
}

bool match_explore(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);
	std::uint32_t handlerRva = 0;
	if (!search_handler_from_ref(*ctx.exe, refRva, &handlerRva)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "explore", match_explore, outHandlerFn, err, L, "explore");
}

} // namespace

CommandExplore& CommandExplore::instance() {
	static CommandExplore g_unit;
	return g_unit;
}

void CommandExplore::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandExplore::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_explore", discover);
}

bool CommandExplore::is_bound() const {
	return bound_;
}

void CommandExplore::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleExplore] bound handler=");
}

int CommandExplore::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "explore", "handler not_bound; refusing native call");
	}

	std::string err;
	std::uintptr_t game = 0;
	if (!dynamic::common::game_objects::game_map_addr(L, &game, err)) {
		return dynamic::console::lua_entry::push_fail(L, "explore", err);
	}

	auto* map = reinterpret_cast<std::uint8_t*>(game + kGameExploreMapDisp);
	if (!SafeMemory::is_access_allowed(map, 0x5400, false)) {
		return dynamic::console::lua_entry::push_fail(L, "explore", "map object (Game+0x4) is not readable; refusing native call");
	}

	std::uint32_t begin = 0;
	std::uint32_t end = 0;
	if (!dynamic::common::game_objects::read_dword(map + kExploreMapIslandVectorBeginDisp, &begin) ||
	    !dynamic::common::game_objects::read_dword(map + kExploreMapIslandVectorEndDisp, &end)) {
		return dynamic::console::lua_entry::push_fail(L, "explore", "island list is not readable; refusing native call");
	}

	std::int64_t count = 0;
	if (end > begin) {
		count = (static_cast<std::int64_t>(end) - begin) / 4;
	}
	if (count < 0) {
		count = 0;
	}
	if (count > 64) {
		count = 64;
	}

	auto* fn = reinterpret_cast<void*>(fn_);
	std::int64_t done = 0;
	for (std::int64_t i = 0; i < count; ++i) {
		if (!dynamic::guarded_thiscall_1(fn, map, static_cast<std::uint32_t>(i))) {
			std::ostringstream msg;
			msg << "island " << i << " faulted (" << dynamic::format_invoke_fault() << ") after " << done << " island(s)";
			return dynamic::console::lua_entry::push_fail(L, "explore", msg.str());
		}
		++done;
	}

	lua_pushboolean(L, 1);
	lua_pushnumber(L, static_cast<lua_Number>(done));
	return 2;
}

} // namespace dynamic::console::command_explore
