#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"
#include "../../../lua_helpers.h"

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

} // namespace

void add_lua_functions(lua_State* L) {
	lua_rawset_cfunction(L, "getActiveProfile", lua_get_active_profile);
	lua_rawset_cfunction(L, "isGetActiveProfileBound", lua_singleton_is_bound<GetProfile>);
	lua_rawset_cfunction(L, "logGetActiveProfileBindings", lua_singleton_log_bindings<GetProfile>);
}

} // namespace dynamic::get_profile