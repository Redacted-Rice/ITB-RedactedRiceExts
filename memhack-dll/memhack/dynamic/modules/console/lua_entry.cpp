#include "stdafx.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../../internal/invoke/invoke_error.h"
#include "../common/game_objects.h"
#include "../get_profile/resolve.h"

#include <string>

namespace dynamic::console::lua_entry {

int push_fail(lua_State* L, const char* entry, const std::string& err) {
	return dynamic::push_invoke_failure(L, std::string("console.") + entry + ": " + err);
}

int invoke_map_thiscall_0(lua_State* L, const bool bound, const std::uintptr_t fn, const char* entry) {
	if (!bound || fn == 0) {
		return push_fail(L, entry, "handler not_bound; refusing native call");
	}
	std::string err;
	std::uint8_t* map = nullptr;
	if (!dynamic::common::game_objects::explore_map(L, &map, err)) {
		return push_fail(L, entry, err);
	}
	if (!dynamic::guarded_thiscall_0(reinterpret_cast<void*>(fn), map)) {
		return push_fail(L, entry, dynamic::seh_fault_message(entry));
	}
	lua_pushboolean(L, 1);
	return 1;
}

int invoke_profile_thiscall_0(lua_State* L, const std::uintptr_t actionFn, const char* entry) {
	if (actionFn == 0) {
		return push_fail(L, entry, "handler not_bound; refusing native call");
	}
	std::string err;
	void* profile = nullptr;
	if (!dynamic::get_profile::GetProfile::get_active_profile(&profile, err)) {
		return push_fail(L, entry, err);
	}
	if (!dynamic::guarded_thiscall_0(reinterpret_cast<void*>(actionFn), profile)) {
		return push_fail(L, entry, dynamic::seh_fault_message(entry));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::lua_entry