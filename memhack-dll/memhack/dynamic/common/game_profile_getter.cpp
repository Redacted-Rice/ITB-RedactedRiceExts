#include "stdafx.h"
#include "game_profile_getter.h"
#include "anchors/ach_command_anchor.h"
#include "../../log.h"

#include <string>

namespace dynamic::common::game_profile_getter {

namespace {

std::uintptr_t g_fnVa = 0;
bool g_bound = false;

bool discover_fn_va(std::uintptr_t& outVa, DiscoveryError& err) {
	outVa = 0;
	if (!ach_command_anchor::is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_command_anchor_not_bound");
		return false;
	}
	const ach_command_anchor::Anchor anchor = ach_command_anchor::get_anchor();
	if (!anchor.ok) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_command_anchor_not_bound");
		return false;
	}
	if (anchor.profileGetterFn == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "profile_getter_not_found");
		return false;
	}
	outVa = anchor.profileGetterFn;
	return true;
}

} // namespace

void reset() {
	g_fnVa = 0;
	g_bound = false;
}

void bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (g_bound) {
		return;
	}
	if (!ach_command_anchor::is_bound()) {
		report.add_failure("common_profile_getter", "not_bound: ach command anchor was not bound");
		return;
	}

	DiscoveryError step{};
	std::uintptr_t fnVa = 0;
	if (!discover_fn_va(fnVa, step)) {
		report.add_failure("common_profile_getter", step.stage, step.code, step.detail);
		return;
	}

	g_fnVa = fnVa;
	g_bound = true;
}

bool is_bound() {
	return g_bound;
}

void log_bound_sites(lua_State* L) {
	if (!g_bound || !L) {
		return;
	}
	const std::string msg = std::string("[CommonProfileGetter] bound getter=") + std::to_string(g_fnVa);
	log(L, msg);
}

std::uintptr_t fn() {
	return g_bound ? g_fnVa : 0;
}

} // namespace dynamic::common::game_profile_getter
