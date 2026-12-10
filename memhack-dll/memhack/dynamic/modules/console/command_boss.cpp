#include "stdafx.h"
#include "command_boss.h"
#include "../common/layout.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../internal/invoke/invoke_error.h"

#include <sstream>

namespace dynamic::console::command_boss {

namespace {

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "boss", dynamic::console::match_map_handler_loose, outHandlerFn, err, L, "boss");
}

} // namespace

CommandBoss& CommandBoss::instance() {
	static CommandBoss g_unit;
	return g_unit;
}

void CommandBoss::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandBoss::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_boss", discover);
}

bool CommandBoss::is_bound() const {
	return bound_;
}

void CommandBoss::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleBoss] bound handler=");
}

int CommandBoss::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "boss", "handler not_bound; refusing native call");
	}

	const lua_Integer maxRounds = (lua_gettop(L) >= 1) ? luaL_checkinteger(L, 1) : 20;
	if (maxRounds < 1 || maxRounds > 200) {
		return dynamic::console::lua_entry::push_fail(L, "boss", "max rounds must be 1..200");
	}

	std::string err;
	std::uint8_t* map = nullptr;
	if (!dynamic::common::game_objects::explore_map(L, &map, err)) {
		return dynamic::console::lua_entry::push_fail(L, "boss", err);
	}

	auto* fn = reinterpret_cast<void*>(fn_);
	std::int64_t done = 0;
	for (lua_Integer round = 0; round < maxRounds; ++round) {
		std::uint32_t state = 0;
		if (!dynamic::common::game_objects::read_dword(map + kExploreMapStateDisp, &state)) {
			std::ostringstream msg;
			msg << "map state is not readable; stopping after " << done << " round(s)";
			return dynamic::console::lua_entry::push_fail(L, "boss", msg.str());
		}
		if (state == kExploreMapStateDone) {
			break;
		}
		if (!dynamic::guarded_thiscall_0(fn, map)) {
			std::ostringstream msg;
			msg << "round " << round << " faulted (" << dynamic::format_invoke_fault() << ") after " << done
			    << " round(s)";
			return dynamic::console::lua_entry::push_fail(L, "boss", msg.str());
		}
		++done;
	}

	lua_pushboolean(L, 1);
	lua_pushnumber(L, static_cast<lua_Number>(done));
	return 2;
}

} // namespace dynamic::console::command_boss
