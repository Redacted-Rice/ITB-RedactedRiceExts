#include "stdafx.h"
#include "command_timetravel.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"

namespace dynamic::console::command_timetravel {

namespace {

bool match_time_travel(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t handlerRva = 0;
	if (!dynamic::console::search_map_handler_loose(exe, refRva, &handlerRva)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "time_travel", match_time_travel, outHandlerFn, err, L, "time_travel");
}

} // namespace

CommandTimeTravel& CommandTimeTravel::instance() {
	static CommandTimeTravel g_unit;
	return g_unit;
}

void CommandTimeTravel::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandTimeTravel::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_time_travel", discover);
}

bool CommandTimeTravel::is_bound() const {
	return bound_;
}

void CommandTimeTravel::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleTimeTravel] bound handler=");
}

int CommandTimeTravel::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "timeTravel", "handler not_bound; refusing native call");
	}
	std::string err;
	void* mission = nullptr;
	if (!dynamic::common::game_objects::mission_object(L, &mission, err)) {
		return dynamic::console::lua_entry::push_fail(L, "timeTravel", err);
	}
	if (!dynamic::guarded_fastcall_0(reinterpret_cast<void*>(fn_), mission)) {
		return dynamic::console::lua_entry::push_fail(L, "timeTravel", dynamic::seh_fault_message("timeTravel"));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_timetravel