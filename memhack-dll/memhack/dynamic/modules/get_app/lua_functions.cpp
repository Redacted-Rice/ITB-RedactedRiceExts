#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"
#include "../../../lua_helpers.h"

namespace dynamic::get_app {

namespace {

int lua_get_app(lua_State* L) {
	(void)L;
	std::uintptr_t app = 0;
	std::string err;
	if (!GetApp::get_app(&app, err)) {
		lua_pushnil(L);
		return 1;
	}
	lua_pushinteger(L, static_cast<lua_Integer>(app));
	return 1;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_rawset_cfunction(L, "getApp", lua_get_app);
	lua_rawset_cfunction(L, "isGetAppBound", lua_singleton_is_bound<GetApp>);
	lua_rawset_cfunction(L, "logGetAppBindings", lua_singleton_log_bindings<GetApp>);
}

} // namespace dynamic::get_app