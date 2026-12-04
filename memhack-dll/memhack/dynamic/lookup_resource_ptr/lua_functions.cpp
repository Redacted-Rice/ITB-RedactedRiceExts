#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"
#include "../bind.h"
#include "../../log.h"

namespace lookup_resource_ptr {

namespace {

int lua_is_bound(lua_State* L) {
	lua_pushboolean(L, dynamic::is_lookup_resource_ptr_bound() ? 1 : 0);
	return 1;
}

int lua_log_bindings(lua_State* L) {
	log_bound_sites(L);
	return 0;
}

int lua_invoke(lua_State* L) {
	if (!is_bound()) {
		lua_pushnil(L);
		return 1;
	}

	const char* path = luaL_checkstring(L, 1);
	const uintptr_t addr = by_path(L, path);
	if (addr != 0) {
		lua_pushinteger(L, static_cast<lua_Integer>(addr));
		return 1;
	}
	lua_pushnil(L);
	return 1;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "isLookupResourcePtrBound");
	lua_pushcfunction(L, lua_is_bound);
	lua_rawset(L, -3);

	lua_pushstring(L, "lookupResourcePtr");
	lua_pushcfunction(L, lua_invoke);
	lua_rawset(L, -3);

	lua_pushstring(L, "logLookupResourcePtrBindings");
	lua_pushcfunction(L, lua_log_bindings);
	lua_rawset(L, -3);
}

} // namespace lookup_resource_ptr