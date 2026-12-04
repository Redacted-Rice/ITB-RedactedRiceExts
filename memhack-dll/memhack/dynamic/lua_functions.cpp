#include "stdafx.h"
#include "lua_functions.h"
#include "bind.h"
#include "lookup_resource_ptr/lua_functions.h"
#include <string>

namespace {

int lua_bind(lua_State* L) {
	std::string err;
	const bool ok = dynamic::bind(err, L);
	lua_pushboolean(L, ok ? 1 : 0);
	if (!ok) {
		lua_pushstring(L, err.c_str());
		return 2;
	}
	return 1;
}

} // namespace

void add_dynamic_functions(lua_State* L) {
	lua_pushstring(L, "bind");
	lua_pushcfunction(L, lua_bind);
	lua_rawset(L, -3);

	lookup_resource_ptr::add_lua_functions(L);
}