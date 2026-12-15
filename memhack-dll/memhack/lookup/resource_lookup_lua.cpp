#include "stdafx.h"
#include "resource_lookup_lua.h"
#include "lookup_resource_ptr.h"
#include "../log.h"

#include <string>

static int lua_bind_lookup_resource_ptr(lua_State* L) {
	std::string err;
	const bool ok = bind_resource_lookup(err, L);
	lua_pushboolean(L, ok ? 1 : 0);
	if (!ok) {
		log(L, std::string("[memhack] ResourceLookup: bind failed: ") + err);
		lua_pushstring(L, err.c_str());
		return 2;
	}
	resource_lookup_log_bound_sites(L);
	return 1;
}

static int lua_invoke_lookup_resource_ptr(lua_State* L) {
	const char* path = luaL_checkstring(L, 1);
	const uintptr_t addr = lookup_resource_ptr_internal(L, path);
	if (addr != 0) {
		lua_pushinteger(L, static_cast<lua_Integer>(addr));
		return 1;
	}
	lua_pushnil(L);
	return 1;
}

void add_lookup_functions(lua_State* L) {
	lua_pushstring(L, "bindLookupResourcePtr");
	lua_pushcfunction(L, lua_bind_lookup_resource_ptr);
	lua_rawset(L, -3);

	lua_pushstring(L, "invokeLookupResourcePtr");
	lua_pushcfunction(L, lua_invoke_lookup_resource_ptr);
	lua_rawset(L, -3);
}