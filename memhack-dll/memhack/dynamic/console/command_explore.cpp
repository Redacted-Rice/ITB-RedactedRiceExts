#include "stdafx.h"
#include "command_explore.h"
#include "layout.h"
#include "console.h"
#include "utils/invoke_helpers.h"
#include "../exe_scan.h"
#include "../invoke_error.h"
#include "../xref_walk.h"
#include "../../log.h"
#include "../../process.h"
#include "../../safememory.h"

#include <cstring>
#include <sstream>
#include <vector>

namespace dynamic::console::command_explore {

namespace {

struct CallSite {
	std::uint32_t siteRva;
	std::uint32_t targetRva;
};

struct ExploreMatch {
	std::uint32_t handlerRva = 0;
};

void collect_call_sites(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t endRva,
	std::vector<CallSite>* sites) {
	if (!sites) {
		return;
	}
	const ExeImageSection* text = exe_text_section(exe);
	if (!text || beginRva < text->rva || endRva > text->rva + text->virtualSize) {
		return;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = beginRva; rva + 5 <= endRva; ++rva) {
		if (base[rva] != 0xE8) {
			continue;
		}
		const std::uint32_t tgt = exe_decode_near_call_rva(exe, rva);
		sites->push_back({ rva, tgt });
	}
}

bool search_island_vector_offsets(const ExeImageInfo& exe, std::uint32_t fnRva, std::uint32_t fnSpan) {
	const std::uint8_t leA[] = { 0xF4, 0x01, 0x00, 0x00 };
	const std::uint8_t leB[] = { 0xF8, 0x01, 0x00, 0x00 };
	bool sawA = false;
	bool sawB = false;
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t i = 0; i + 4 <= fnSpan; ++i) {
		const std::uint8_t* p = base + fnRva + i;
		if (!sawA && std::memcmp(p, leA, 4) == 0) {
			sawA = true;
		}
		if (!sawB && std::memcmp(p, leB, 4) == 0) {
			sawB = true;
		}
	}
	return sawA && sawB;
}

bool search_handler_from_ref(const ExeImageInfo& exe, std::uint32_t refRva, std::uint32_t* handlerRva) {
	std::vector<CallSite> sites;
	collect_call_sites(exe, refRva, refRva + 0x220, &sites);

	for (std::size_t i = 0; i + 1 < sites.size(); ++i) {
		const std::uint32_t t1 = sites[i].targetRva;
		const std::uint32_t t2 = sites[i + 1].targetRva;
		if (sites[i + 1].siteRva > sites[i].siteRva + 0x80) {
			continue;
		}
		if (!exe_match_seh_routine(exe, t1) || !exe_match_seh_routine(exe, t2)) {
			continue;
		}
		if (!search_island_vector_offsets(exe, t2, 0x600)) {
			continue;
		}
		*handlerRva = t2;
		return true;
	}

	bool sawToken = false;
	for (const CallSite& site : sites) {
		if (!exe_match_seh_routine(exe, site.targetRva)) {
			continue;
		}
		if (!sawToken) {
			sawToken = true;
			continue;
		}
		if (!search_island_vector_offsets(exe, site.targetRva, 0x600)) {
			continue;
		}
		*handlerRva = site.targetRva;
		return true;
	}
	return false;
}

bool match_explore(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	auto* out = static_cast<ExploreMatch*>(result);
	std::uint32_t handlerRva = 0;
	if (!search_handler_from_ref(*ctx.exe, refRva, &handlerRva)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	outHandlerFn = 0;
	ExploreMatch match{};
	if (!dynamic::xref_walk::walk_string_command(exe, "explore", match_explore, &match, err)) {
		err.detail = std::string("explore ") + err.detail;
		return false;
	}
	outHandlerFn = exe_rva_to_va(exe, match.handlerRva);
	std::ostringstream detail;
	detail << "handlerRva=0x" << std::hex << match.handlerRva;
	log_discovered_command(L, "explore", detail.str());
	return true;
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
	if (bound_) {
		return;
	}
	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure("console_explore", DiscoveryStage::Exe, "no_process");
		return;
	}
	DiscoveryError err{};
	if (!discover(image, fn_, err, L)) {
		report.add_failure("console_explore", err.stage, err.code, err.detail);
		return;
	}
	bound_ = true;
}

bool CommandExplore::is_bound() const {
	return bound_;
}

void CommandExplore::log_bound_sites(lua_State* L) const {
	if (!L || !bound_) {
		return;
	}
	log(L, std::string("[ConsoleExplore] bound handler=") + std::to_string(fn_));
}

int CommandExplore::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return utils::push_fail(L, "explore", "handler not_bound; refusing native call");
	}

	std::string err;
	std::uintptr_t game = 0;
	if (!utils::game_map_addr(L, &game, err)) {
		return utils::push_fail(L, "explore", err);
	}

	auto* map = reinterpret_cast<std::uint8_t*>(game + kGameExploreMapDisp);
	if (!SafeMemory::is_access_allowed(map, 0x5400, false)) {
		return utils::push_fail(L, "explore", "map object (Game+0x4) is not readable; refusing native call");
	}

	std::uint32_t begin = 0;
	std::uint32_t end = 0;
	const auto* gameBase = reinterpret_cast<const std::uint8_t*>(game);
	if (!utils::read_dword(gameBase + kGameIslandVectorBeginDisp, &begin) ||
	    !utils::read_dword(gameBase + kGameIslandVectorEndDisp, &end)) {
		return utils::push_fail(L, "explore", "island list is not readable; refusing native call");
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
		if (!utils::guarded_thiscall_1(fn, map, static_cast<std::uint32_t>(i))) {
			std::ostringstream msg;
			msg << "island " << i << " faulted (" << dynamic::format_invoke_fault() << ") after " << done << " island(s)";
			return utils::push_fail(L, "explore", msg.str());
		}
		++done;
	}

	lua_pushboolean(L, 1);
	lua_pushnumber(L, static_cast<lua_Number>(done));
	return 2;
}

} // namespace dynamic::console::command_explore
