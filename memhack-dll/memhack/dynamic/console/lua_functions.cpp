#include "stdafx.h"
#include "lua_functions.h"
#include "console.h"
#include "command_explore.h"
#include "command_rich.h"
#include "command_ach.h"

namespace dynamic::console {

namespace {

int lua_is_bound(lua_State* L) {
	lua_pushboolean(L, Console::instance().is_bound() ? 1 : 0);
	return 1;
}

int lua_log_bindings(lua_State* L) {
	Console::instance().log_bound_sites(L);
	return 0;
}

int lua_explore(lua_State* L) {
	return command_explore::CommandExplore::instance().invoke(L);
}

int lua_rich(lua_State* L) {
	return command_rich::CommandRich::instance().invoke(L);
}

int lua_rich_resources(lua_State* L) {
	return command_rich::CommandRich::instance().invoke_resources(L);
}

int lua_rich_reputation(lua_State* L) {
	return command_rich::CommandRich::instance().invoke_reputation(L);
}

int lua_ach(lua_State* L) {
	return command_ach::CommandAch::instance().invoke(L);
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_newtable(L);

	lua_pushstring(L, "isBound");
	lua_pushcfunction(L, lua_is_bound);
	lua_rawset(L, -3);

	lua_pushstring(L, "logBindings");
	lua_pushcfunction(L, lua_log_bindings);
	lua_rawset(L, -3);

	lua_pushstring(L, "explore");
	lua_pushcfunction(L, lua_explore);
	lua_rawset(L, -3);

	lua_pushstring(L, "rich");
	lua_pushcfunction(L, lua_rich);
	lua_rawset(L, -3);

	lua_pushstring(L, "richResources");
	lua_pushcfunction(L, lua_rich_resources);
	lua_rawset(L, -3);

	lua_pushstring(L, "richReputation");
	lua_pushcfunction(L, lua_rich_reputation);
	lua_rawset(L, -3);

	lua_pushstring(L, "ach");
	lua_pushcfunction(L, lua_ach);
	lua_rawset(L, -3);

	lua_setfield(L, -2, "console");
}

} // namespace dynamic::console
