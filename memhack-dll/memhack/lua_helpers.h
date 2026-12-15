#ifndef LUA_HELPERS_H
#define LUA_HELPERS_H

#pragma once
#include "lua.hpp"
#include <cstdarg>

// Lua 5.1's lua_pushfstring / luaL_error do not support many CRT specifiers (%p, %lu, %zu, etc.).
// Use this for any formatted error shown to Lua code.
void luaL_errorf(lua_State* L, const char* fmt, ...);

template <typename type>
type lua_to(lua_State* L, int index);

template <typename type>
void lua_push(lua_State* L, type value);

template <typename type>
void lua_checktype(lua_State* L, int index);

// Lua 5.1 equivalent of luaL_testudata
void* lua_testudata(lua_State* L, int idx, const char* tname);

// Register on the table currently at relative index -1 (key/value pairs are pushed above it).
inline void lua_rawset_cfunction(lua_State* L, const char* name, lua_CFunction fn) {
	lua_pushstring(L, name);
	lua_pushcfunction(L, fn);
	lua_rawset(L, -3);
}

inline void lua_rawset_integer(lua_State* L, const char* name, lua_Integer value) {
	lua_pushstring(L, name);
	lua_pushinteger(L, value);
	lua_rawset(L, -3);
}

inline void lua_rawset_string(lua_State* L, const char* name, const char* value) {
	lua_pushstring(L, name);
	lua_pushstring(L, value);
	lua_rawset(L, -3);
}

// Thin Lua entry points for memhack singleton types (dynamic modules, console commands, etc.).
template <typename Singleton>
int lua_singleton_is_bound(lua_State* L) {
	lua_pushboolean(L, Singleton::instance().is_bound() ? 1 : 0);
	return 1;
}

template <typename Singleton>
int lua_singleton_log_bindings(lua_State* L) {
	Singleton::instance().log_bound_sites(L);
	return 0;
}

template <typename Singleton, int (Singleton::*MemberFn)(lua_State*)>
int lua_singleton_member(lua_State* L) {
	return (Singleton::instance().*MemberFn)(L);
}

#endif
