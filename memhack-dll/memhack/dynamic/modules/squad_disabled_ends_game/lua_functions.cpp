#include "stdafx.h"
#include "lua_functions.h"
#include "patch.h"
#include "../../internal/invoke/invoke_error.h"

#include <string>

namespace dynamic::squad_disabled_ends_game {

namespace {

constexpr const char* kSetEntry = "setMechsDisabledEndsGame";
constexpr const char* kGetEntry = "getMechsDisabledEndsGame";

int lua_is_bound(lua_State* L) {
	lua_pushboolean(L, SquadDisabledEndsGame::instance().is_bound() ? 1 : 0);
	return 1;
}

int lua_log_bindings(lua_State* L) {
	SquadDisabledEndsGame::instance().log_bound_sites(L);
	return 0;
}

int lua_set_mechs_disabled_ends_game(lua_State* L) {
	const bool endsGame = (lua_gettop(L) >= 1) ? (lua_toboolean(L, 1) != 0) : true;

	std::string err;
	if (SquadDisabledEndsGame::instance().set_ends_game(endsGame, err) == 0) {
		return dynamic::push_invoke_failure(L, std::string(kSetEntry) + ": " + err);
	}
	lua_pushboolean(L, 1);
	return 1;
}

int lua_get_mechs_disabled_ends_game(lua_State* L) {
	bool endsGame = false;
	std::string err;
	if (SquadDisabledEndsGame::instance().get_ends_game(endsGame, err) == 0) {
		return dynamic::push_invoke_failure(L, std::string(kGetEntry) + ": " + err);
	}
	lua_pushboolean(L, endsGame ? 1 : 0);
	return 1;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_pushstring(L, "logMechsDisabledEndsGameBindings");
	lua_pushcfunction(L, lua_log_bindings);
	lua_rawset(L, -3);

	lua_pushstring(L, "isMechsDisabledEndsGameBound");
	lua_pushcfunction(L, lua_is_bound);
	lua_rawset(L, -3);

	lua_pushstring(L, kGetEntry);
	lua_pushcfunction(L, lua_get_mechs_disabled_ends_game);
	lua_rawset(L, -3);

	lua_pushstring(L, kSetEntry);
	lua_pushcfunction(L, lua_set_mechs_disabled_ends_game);
	lua_rawset(L, -3);
}

} // namespace dynamic::squad_disabled_ends_game