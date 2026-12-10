#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../../log.h"

#include <string>

namespace dynamic::lookup_resource_ptr {

namespace {

int lua_is_bound(lua_State* L) {
	lua_pushboolean(L, LookupResourcePtr::instance().is_bound() ? 1 : 0);
	return 1;
}

int lua_log_bindings(lua_State* L) {
	LookupResourcePtr::instance().log_bound_sites(L);
	return 0;
}

int lua_invoke(lua_State* L) {
	const char* path = luaL_checkstring(L, 1);

	const char* entry = "lookupResourcePtr";

	if (!LookupResourcePtr::instance().is_bound()) {
		return dynamic::push_invoke_failure(
			L, std::string("lookup.") + entry + ": not_bound; refusing native call (call dynamic:bind() first)");
	}

	const uintptr_t addr = by_path(L, path);
	if (addr != 0) {
		lua_pushinteger(L, static_cast<lua_Integer>(addr));
		return 1;
	}

	const char* err = dynamic::invoke_last_error();
	return dynamic::push_invoke_failure(L,
	                                    std::string("lookup.") + entry + ": " + (err ? err : "not_in_cache"));
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "logLookupResourcePtrBindings");
	lua_pushcfunction(L, lua_log_bindings);
	lua_rawset(L, -3);

	lua_pushstring(L, "isLookupResourcePtrBound");
	lua_pushcfunction(L, lua_is_bound);
	lua_rawset(L, -3);

	lua_pushstring(L, "lookupResourcePtr");
	lua_pushcfunction(L, lua_invoke);
	lua_rawset(L, -3);
}

} // namespace dynamic::lookup_resource_ptr
