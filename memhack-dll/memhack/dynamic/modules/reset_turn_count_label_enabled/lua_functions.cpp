#include "stdafx.h"
#include "lua_functions.h"
#include "patch.h"
#include "../../internal/invoke/invoke_error.h"

#include <string>

namespace dynamic::reset_turn_count_label_enabled {

namespace {

constexpr const char* kSetEntry = "setResetTurnCountLabelEnabled";
constexpr const char* kGetEntry = "getResetTurnCountLabelEnabled";

int lua_is_bound(lua_State* L) {
	lua_pushboolean(L, ResetTurnCountLabelEnabled::instance().is_bound() ? 1 : 0);
	return 1;
}

int lua_log_bindings(lua_State* L) {
	ResetTurnCountLabelEnabled::instance().log_bound_sites(L);
	return 0;
}

int lua_set_label_enabled(lua_State* L) {
	const bool enabled = (lua_gettop(L) >= 1) ? (lua_toboolean(L, 1) != 0) : true;

	std::string err;
	if (ResetTurnCountLabelEnabled::instance().set_label_enabled(enabled, err) == 0) {
		return dynamic::push_invoke_failure(L, std::string(kSetEntry) + ": " + err);
	}
	lua_pushboolean(L, 1);
	return 1;
}

int lua_get_label_enabled(lua_State* L) {
	bool enabled = false;
	std::string err;
	if (ResetTurnCountLabelEnabled::instance().get_label_enabled(enabled, err) == 0) {
		return dynamic::push_invoke_failure(L, std::string(kGetEntry) + ": " + err);
	}
	lua_pushboolean(L, enabled ? 1 : 0);
	return 1;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "logResetTurnCountLabelEnabledBindings");
	lua_pushcfunction(L, lua_log_bindings);
	lua_rawset(L, -3);

	lua_pushstring(L, "isResetTurnCountLabelEnabledBound");
	lua_pushcfunction(L, lua_is_bound);
	lua_rawset(L, -3);

	lua_pushstring(L, kGetEntry);
	lua_pushcfunction(L, lua_get_label_enabled);
	lua_rawset(L, -3);

	lua_pushstring(L, kSetEntry);
	lua_pushcfunction(L, lua_set_label_enabled);
	lua_rawset(L, -3);
}

} // namespace dynamic::reset_turn_count_label_enabled