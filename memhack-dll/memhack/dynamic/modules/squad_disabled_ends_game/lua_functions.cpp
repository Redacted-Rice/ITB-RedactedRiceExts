#include "stdafx.h"
#include "lua_functions.h"
#include "patch.h"
#include "../../internal/invoke/invoke_error.h"
#include "../../../lua_helpers.h"

#include <string>

namespace dynamic::squad_disabled_ends_game {

namespace {

constexpr const char* kSetEntry = "setMechsDisabledEndsGame";
constexpr const char* kGetEntry = "getMechsDisabledEndsGame";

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
	lua_rawset_cfunction(L, "logMechsDisabledEndsGameBindings", lua_singleton_log_bindings<SquadDisabledEndsGame>);
	lua_rawset_cfunction(L, "isMechsDisabledEndsGameBound", lua_singleton_is_bound<SquadDisabledEndsGame>);
	lua_rawset_cfunction(L, kGetEntry, lua_get_mechs_disabled_ends_game);
	lua_rawset_cfunction(L, kSetEntry, lua_set_mechs_disabled_ends_game);
}

} // namespace dynamic::squad_disabled_ends_game