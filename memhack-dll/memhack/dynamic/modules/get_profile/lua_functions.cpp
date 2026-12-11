#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"

namespace dynamic::get_profile {

namespace {

int lua_get_active_profile(lua_State* L) {
	(void)L;
	void* profile = nullptr;
	std::string err;
	if (!GetProfile::get_active_profile(&profile, err)) {
		lua_pushnil(L);
		return 1;
	}
	lua_pushinteger(L, static_cast<lua_Integer>(reinterpret_cast<std::uintptr_t>(profile)));
	return 1;
}

int lua_is_get_active_profile_bound(lua_State* L) {
	lua_pushboolean(L, GetProfile::instance().is_bound() ? 1 : 0);
	return 1;
}

int lua_log_get_active_profile_bindings(lua_State* L) {
	if (!L) {
		return 0;
	}
	GetProfile::instance().log_bound_sites(L);
	return 0;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "getActiveProfile");
	lua_pushcfunction(L, lua_get_active_profile);
	lua_rawset(L, -3);

	lua_pushstring(L, "isGetActiveProfileBound");
	lua_pushcfunction(L, lua_is_get_active_profile_bound);
	lua_rawset(L, -3);

	lua_pushstring(L, "logGetActiveProfileBindings");
	lua_pushcfunction(L, lua_log_get_active_profile_bindings);
	lua_rawset(L, -3);
}

} // namespace dynamic::get_profile