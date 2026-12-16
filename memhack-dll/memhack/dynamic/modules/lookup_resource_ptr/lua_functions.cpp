#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../../log.h"
#include "../../../lua_helpers.h"

#include <string>

namespace dynamic::lookup_resource_ptr {

namespace {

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
	lua_rawset_cfunction(L, "logLookupResourcePtrBindings", lua_singleton_log_bindings<LookupResourcePtr>);
	lua_rawset_cfunction(L, "isLookupResourcePtrBound", lua_singleton_is_bound<LookupResourcePtr>);
	lua_rawset_cfunction(L, "lookupResourcePtr", lua_invoke);
}

} // namespace dynamic::lookup_resource_ptr
