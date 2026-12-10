#include "stdafx.h"
#include "lua_functions.h"
#include "anchors/null_resource_anchor.h"
#include "anchors/ach_command_anchor.h"
#include "string_ctor.h"
#include "game_profile_getter.h"

namespace dynamic::common {

namespace {

int lua_log_bound_sites(lua_State* L) {
	if (!L) {
		return 0;
	}
	// Anchors
	null_resource_anchor::NullResourceAnchor::instance().log_bound_sites(L);
	ach_command_anchor::AchCommandAnchor::instance().log_bound_sites(L);

	// Common
	string_ctor::StringCtor::instance().log_bound_sites(L);
	game_profile_getter::GameProfileGetter::instance().log_bound_sites(L);
	return 0;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "logCommonBindings");
	lua_pushcfunction(L, lua_log_bound_sites);
	lua_rawset(L, -3);
}

} // namespace dynamic::common
