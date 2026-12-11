#include "stdafx.h"
#include "command_ach.h"
#include "../common/layout.h"
#include "console.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../../internal/invoke/lua_args.h"
#include "../get_profile/resolve.h"
#include "../common/anchors/ach_command_anchor.h"
#include "../common/string_ctor.h"
#include "../../../log.h"
#include "../../../process.h"
#include "../../../safememory.h"

#include <sstream>
#include <string>

namespace dynamic::console::command_ach {

namespace {

bool discover(const ExeImageInfo& /*exe*/, std::uintptr_t& outAddFn, std::uintptr_t& outSyncFn, DiscoveryError& err,
	lua_State* L) {
	outAddFn = 0;
	outSyncFn = 0;
	auto& achAnchor = dynamic::common::ach_command_anchor::AchCommandAnchor::instance();

	if (!achAnchor.is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_command_anchor_not_bound");
		err.detail = std::string("ach ") + err.detail;
		return false;
	}
	const dynamic::common::ach_command_anchor::Anchor anchor = achAnchor.get_anchor();
	if (!anchor.ok) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_command_anchor_not_bound");
		err.detail = std::string("ach ") + err.detail;
		return false;
	}
	if (anchor.addFn == 0 || anchor.syncFn == 0) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_sites_missing");
		err.detail = std::string("ach ") + err.detail;
		return false;
	}

	outAddFn = anchor.addFn;
	outSyncFn = anchor.syncFn;
	std::ostringstream detail;
	detail << "add=" << anchor.addFn << " sync=" << anchor.syncFn;
	log_discovered_command(L, "ach", detail.str());
	return true;
}

} // namespace

CommandAch& CommandAch::instance() {
	static CommandAch g_unit;
	return g_unit;
}

void CommandAch::reset() {
	addFn_ = 0;
	syncFn_ = 0;
	bound_ = false;
}

void CommandAch::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}
	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure("console_ach", DiscoveryStage::Exe, "no_process");
		return;
	}
	DiscoveryError err{};
	if (!discover(image, addFn_, syncFn_, err, L)) {
		report.add_failure("console_ach", err.stage, err.code, err.detail);
		return;
	}
	bound_ = true;
}

bool CommandAch::is_bound() const {
	return bound_;
}

void CommandAch::log_bound_sites(lua_State* L) const {
	if (!L || !bound_) {
		return;
	}
	log(L, std::string("[ConsoleAch] bound add=") + std::to_string(addFn_)
		+ " sync=" + std::to_string(syncFn_));
}

int CommandAch::invoke(lua_State* L) {
	if (!bound_) {
		return dynamic::console::lua_entry::push_fail(L, "ach", "not_bound; refusing native call (call dynamic:bind() first)");
	}

	std::string err;
	const char* name = nullptr;
	if (!dynamic::lua_args::checked_name(L, 1, &name, err)) {
		return dynamic::console::lua_entry::push_fail(L, "ach", err);
	}

	void* profile = nullptr;
	if (!dynamic::get_profile::GetProfile::get_active_profile(&profile, err)) {
		return dynamic::console::lua_entry::push_fail(L, "ach", err);
	}

	auto* profileAch = static_cast<std::uint8_t*>(profile) + kProfileAchievementsFieldDisp;
	if (!SafeMemory::is_access_allowed(profileAch, 0x40, true)) {
		return dynamic::console::lua_entry::push_fail(L, "ach", "profile+0x70 is not writable; refusing native call");
	}

	auto& stringCtor = dynamic::common::string_ctor::StringCtor::instance();
	if (!stringCtor.is_bound()) {
		return dynamic::console::lua_entry::push_fail(L, "ach", "std::string ctor not_bound; refusing native call");
	}
	const std::uintptr_t stringCtorFn = stringCtor.fn();
	if (stringCtorFn == 0) {
		return dynamic::console::lua_entry::push_fail(L, "ach", "std::string ctor unavailable");
	}
	if (addFn_ == 0 || syncFn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "ach", "handlers not_bound; refusing native call");
	}
	if (!dynamic::guarded_ach_add_with_name(stringCtorFn, reinterpret_cast<void*>(addFn_), profileAch, name)) {
		return dynamic::console::lua_entry::push_fail(L, "ach", dynamic::seh_fault_message("add achievement"));
	}
	if (!dynamic::guarded_thiscall_0(reinterpret_cast<void*>(syncFn_), profile)) {
		return dynamic::console::lua_entry::push_fail(L, "ach", dynamic::seh_fault_message("profile sync"));
	}

	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_ach
