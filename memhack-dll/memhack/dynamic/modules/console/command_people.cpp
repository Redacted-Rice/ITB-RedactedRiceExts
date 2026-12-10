#include "stdafx.h"
#include "command_people.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../common/game_profile_getter.h"
#include "../../internal/scan/exe_scan.h"

#include <cstring>
#include <sstream>
#include <vector>

namespace dynamic::console::command_people {

namespace {

constexpr std::uint8_t kPeoplePrefix[] = { 0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08, 0x57 };

bool match_people_prefix(const ExeImageInfo& exe, std::uint32_t rva) {
	if (!exe_rva_readable(exe, rva, sizeof(kPeoplePrefix))) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	return std::memcmp(base + rva, kPeoplePrefix, sizeof(kPeoplePrefix)) == 0;
}

bool match_people(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t branch = 0;
	if (!dynamic::scan::find_console_branch_body(exe, refRva, &branch)) {
		return false;
	}

	std::vector<std::uint32_t> callees;
	if (!dynamic::scan::collect_near_callees_in_window(exe, branch, 0x120u, &callees)) {
		return false;
	}

	std::uint32_t getterRva = 0;
	auto& profileGetter = dynamic::common::game_profile_getter::GameProfileGetter::instance();
	if (profileGetter.is_bound() && profileGetter.fn() != 0) {
		getterRva = exe_va_to_rva(exe, profileGetter.fn());
	}

	bool sawGetter = (getterRva == 0);
	for (const std::uint32_t tgt : callees) {
		if (getterRva != 0 && tgt == getterRva) {
			sawGetter = true;
			continue;
		}
		if (!sawGetter) {
			continue;
		}
		if (match_people_prefix(exe, tgt)) {
			out->handlerRva = tgt;
			return true;
		}
	}

	for (const std::uint32_t tgt : callees) {
		if (match_people_prefix(exe, tgt)) {
			out->handlerRva = tgt;
			return true;
		}
	}
	return false;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outSetterFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "people", match_people, outSetterFn, err, L, "people");
}

} // namespace

CommandPeople& CommandPeople::instance() {
	static CommandPeople g_unit;
	return g_unit;
}

void CommandPeople::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandPeople::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_people", discover);
}

bool CommandPeople::is_bound() const {
	return bound_;
}

void CommandPeople::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsolePeople] bound setter=");
}

int CommandPeople::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "people", "handler not_bound; refusing native call");
	}

	const lua_Integer count = luaL_checkinteger(L, 1);
	if (count < 0 || count > 999) {
		return dynamic::console::lua_entry::push_fail(L, "people", "count must be 0..999");
	}

	std::string err;
	void* profile = nullptr;
	if (!dynamic::common::game_objects::active_profile(L, &profile, err)) {
		return dynamic::console::lua_entry::push_fail(L, "people", err);
	}
	if (!dynamic::guarded_thiscall_1(reinterpret_cast<void*>(fn_), profile, static_cast<std::uint32_t>(count))) {
		return dynamic::console::lua_entry::push_fail(L, "people", dynamic::seh_fault_message("people"));
	}

	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_people
