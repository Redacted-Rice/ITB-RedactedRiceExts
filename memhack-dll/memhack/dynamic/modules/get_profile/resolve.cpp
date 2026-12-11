#include "stdafx.h"
#include "resolve.h"
#include "../common/anchors/ach_command_anchor.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../../log.h"
#include "../../../safememory.h"

#include <string>

namespace dynamic::get_profile {

namespace {

using ProfileGetterFn = void*(__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
	std::uint32_t);

struct MsStringByValue {
	std::uint32_t words[6];
};

MsStringByValue empty_string() {
	MsStringByValue s{};
	s.words[5] = 15;
	return s;
}

bool guarded_profile_getter(void* fn, const void* msStringWords, void** out) {
	clear_invoke_state();
	const auto* words = static_cast<const std::uint32_t*>(msStringWords);
	__try {
		*out = reinterpret_cast<ProfileGetterFn>(fn)(words[0], words[1], words[2], words[3], words[4], words[5]);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool discover_fn_va(std::uintptr_t& outVa, DiscoveryError& err) {
	outVa = 0;
	auto& achAnchor = dynamic::common::ach_command_anchor::AchCommandAnchor::instance();
	if (!achAnchor.is_bound()) {
		discovery_error_set(err, DiscoveryStage::Validate, "ach_command_anchor_not_bound");
		return false;
	}
	const dynamic::common::ach_command_anchor::Anchor anchor = achAnchor.get_anchor();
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

GetProfile& GetProfile::instance() {
	static GetProfile g_unit;
	return g_unit;
}

void GetProfile::reset() {
	fnVa_ = 0;
	bound_ = false;
}

void GetProfile::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (bound_) {
		return;
	}
	if (!dynamic::common::ach_command_anchor::AchCommandAnchor::instance().is_bound()) {
		report.add_failure("get_profile", "not_bound: ach command anchor was not bound");
		return;
	}

	DiscoveryError step{};
	std::uintptr_t fnVa = 0;
	if (!discover_fn_va(fnVa, step)) {
		report.add_failure("get_profile", step.stage, step.code, step.detail);
		return;
	}

	fnVa_ = fnVa;
	bound_ = true;
}

bool GetProfile::is_bound() const {
	return bound_;
}

void GetProfile::log_bound_sites(lua_State* L) const {
	if (!bound_ || !L) {
		return;
	}
	const std::string msg = std::string("[GetProfile] bound getter=") + std::to_string(fnVa_);
	log(L, msg);
}

std::uintptr_t GetProfile::fn() const {
	return bound_ ? fnVa_ : 0;
}

bool GetProfile::get_active_profile(void** outProfile, std::string& err) {
	return instance().get_active_profile_impl(outProfile, err);
}

bool GetProfile::get_active_profile_impl(void** outProfile, std::string& err) {
	if (!outProfile) {
		err = "outProfile is null";
		return false;
	}
	*outProfile = nullptr;
	if (!bound_) {
		err = "profile getter not_bound; refusing native call";
		return false;
	}
	if (fnVa_ == 0) {
		err = "profile getter unavailable";
		return false;
	}

	const MsStringByValue empty = empty_string();
	void* profile = nullptr;
	if (!guarded_profile_getter(reinterpret_cast<void*>(fnVa_), &empty, &profile)) {
		err = std::string("profile getter faulted inside the game (") + format_invoke_fault()
		      + "); caught by SEH";
		return false;
	}
	if (!profile || reinterpret_cast<std::uintptr_t>(profile) < 0x10000) {
		err = "profile object unavailable (no active save?)";
		return false;
	}
	if (!SafeMemory::is_access_allowed(profile, 0x40, false)) {
		err = "profile object is not readable; refusing native call";
		return false;
	}
	*outProfile = profile;
	return true;
}

} // namespace dynamic::get_profile