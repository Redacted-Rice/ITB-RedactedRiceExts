#include "stdafx.h"
#include "command_leave.h"
#include "utils/discover_helpers.h"
#include "utils/invoke_helpers.h"

namespace dynamic::console::command_leave {

namespace {

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return utils::discover_string_handler(exe, "leave", utils::match_map_handler_loose, outHandlerFn, err, L, "leave");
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
	utils::bind_single_handler(bound_, fn_, report, L, "console_leave", discover);
}

bool CommandLeave::is_bound() const {
	return bound_;
}

void CommandLeave::log_bound_sites(lua_State* L) const {
	utils::log_bound_handler(L, bound_, fn_, "[ConsoleLeave] bound handler=");
}

int CommandLeave::invoke(lua_State* L) {
	return utils::invoke_map_thiscall_0(L, bound_, fn_, "leave");
}

} // namespace dynamic::console::command_leave
