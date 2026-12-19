#include "stdafx.h"
#include "command_leave.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"

namespace dynamic::console::command_leave {

namespace {

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "leave", dynamic::console::match_map_handler_loose, outHandlerFn, err, L, "leave");
}

} // namespace

CommandLeave& CommandLeave::instance() {
	static CommandLeave g_unit;
	return g_unit;
}

void CommandLeave::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandLeave::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_leave", discover);
}

bool CommandLeave::is_bound() const {
	return bound_;
}

void CommandLeave::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleLeave] bound handler=");
}

int CommandLeave::invoke(lua_State* L) {
	return dynamic::console::lua_entry::invoke_map_thiscall_0(L, bound_, fn_, "leave");
}

} // namespace dynamic::console::command_leave
