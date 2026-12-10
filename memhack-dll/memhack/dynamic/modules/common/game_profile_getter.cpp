#include "stdafx.h"
#include "game_profile_getter.h"
#include "anchors/ach_command_anchor.h"
#include "../../../log.h"

#include <string>

namespace dynamic::common::game_profile_getter {

namespace {

bool discover_fn_va(std::uintptr_t& outVa, DiscoveryError& err) {
	outVa = 0;
	auto& achAnchor = ach_command_anchor::AchCommandAnchor::instance();
	if (!achAnchor.is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_command_anchor_not_bound");
		return false;
	}
	const ach_command_anchor::Anchor anchor = achAnchor.get_anchor();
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

GameProfileGetter& GameProfileGetter::instance() {
	static GameProfileGetter g_unit;
	return g_unit;
}

void GameProfileGetter::reset() {
	fnVa_ = 0;
	bound_ = false;
}

void GameProfileGetter::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (bound_) {
		return;
	}
	if (!ach_command_anchor::AchCommandAnchor::instance().is_bound()) {
		report.add_failure("common_profile_getter", "not_bound: ach command anchor was not bound");
		return;
	}

	DiscoveryError step{};
	std::uintptr_t fnVa = 0;
	if (!discover_fn_va(fnVa, step)) {
		report.add_failure("common_profile_getter", step.stage, step.code, step.detail);
		return;
	}

	fnVa_ = fnVa;
	bound_ = true;
}

bool GameProfileGetter::is_bound() const {
	return bound_;
}

void GameProfileGetter::log_bound_sites(lua_State* L) const {
	if (!bound_ || !L) {
		return;
	}
	const std::string msg = std::string("[CommonProfileGetter] bound getter=") + std::to_string(fnVa_);
	log(L, msg);
}

std::uintptr_t GameProfileGetter::fn() const {
	return bound_ ? fnVa_ : 0;
}

} // namespace dynamic::common::game_profile_getter
