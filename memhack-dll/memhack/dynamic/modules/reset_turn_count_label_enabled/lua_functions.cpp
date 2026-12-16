#include "stdafx.h"
#include "lua_functions.h"
#include "patch.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../../lua_helpers.h"

#include <string>

namespace dynamic::reset_turn_count_label_enabled {

namespace {

constexpr const char* kSetEntry = "setResetTurnCountLabelEnabled";
constexpr const char* kGetEntry = "getResetTurnCountLabelEnabled";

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
	lua_rawset_cfunction(L, "logResetTurnCountLabelEnabledBindings", lua_singleton_log_bindings<ResetTurnCountLabelEnabled>);
	lua_rawset_cfunction(L, "isResetTurnCountLabelEnabledBound", lua_singleton_is_bound<ResetTurnCountLabelEnabled>);
	lua_rawset_cfunction(L, kGetEntry, lua_get_label_enabled);
	lua_rawset_cfunction(L, kSetEntry, lua_set_label_enabled);
}

} // namespace dynamic::reset_turn_count_label_enabled