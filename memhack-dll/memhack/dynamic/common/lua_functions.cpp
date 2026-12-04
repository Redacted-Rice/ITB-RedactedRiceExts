#include "stdafx.h"
#include "lua_functions.h"
#include "string_ctor.h"
#include "game_profile_getter.h"

namespace dynamic::common {

namespace {

int lua_log_bound_sites(lua_State* L) {
	log_bound_sites(L);
	return 0;
}

} // namespace

void log_bound_sites(lua_State* L) {
	if (!L) {
		return;
	}
	string_ctor::log_bound_sites(L);
	game_profile_getter::log_bound_sites(L);
}

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "logCommonBindings");
	lua_pushcfunction(L, lua_log_bound_sites);
	lua_rawset(L, -3);
}

} // namespace dynamic::common