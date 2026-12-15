#include "stdafx.h"
#include "lua_functions.h"
#include "console.h"
#include "command_ach.h"
#include "command_boss.h"
#include "command_explore.h"
#include "command_final.h"
#include "command_leave.h"
#include "command_people.h"
#include "command_rich.h"
#include "command_unlock.h"
#include "command_xp.h"
#include "command_win.h"
#include "command_kill.h"
#include "command_instantwin.h"
#include "command_timetravel.h"
#include "command_cores.h"
#include "utils/invoke_helpers.h"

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

int lua_ach(lua_State* L) {
	return command_ach::CommandAch::instance().invoke(L);
}

int lua_boss(lua_State* L) {
	return command_boss::CommandBoss::instance().invoke(L);
}

int lua_explore(lua_State* L) {
	return command_explore::CommandExplore::instance().invoke(L);
}

int lua_final(lua_State* L) {
	return command_final::CommandFinal::instance().invoke(L);
}

int lua_leave(lua_State* L) {
	return command_leave::CommandLeave::instance().invoke(L);
}

int lua_people(lua_State* L) {
	return command_people::CommandPeople::instance().invoke(L);
}

int lua_rich(lua_State* L) {
	return command_rich::CommandRich::instance().invoke(L);
}

int lua_rich_reputation(lua_State* L) {
	return command_rich::CommandRich::instance().invoke_reputation(L);
}

int lua_rich_resources(lua_State* L) {
	return command_rich::CommandRich::instance().invoke_resources(L);
}

int lua_unlock_all(lua_State* L) {
	return command_unlock::CommandUnlock::instance().invoke_all(L);
}

int lua_unlock_all_achievements(lua_State* L) {
	return command_unlock::CommandUnlock::instance().invoke_all_achievements(L);
}

int lua_xp(lua_State* L) {
	return command_xp::CommandXp::instance().invoke(L);
}

int lua_win(lua_State* L) {
	return command_win::CommandWin::instance().invoke(L);
}

int lua_kill(lua_State* L) {
	return command_kill::CommandKill::instance().invoke(L);
}

int lua_instant_win(lua_State* L) {
	return command_instantwin::CommandInstantWin::instance().invoke(L);
}

int lua_time_travel(lua_State* L) {
	return command_timetravel::CommandTimeTravel::instance().invoke(L);
}

int lua_cores(lua_State* L) {
	return command_cores::CommandCores::instance().invoke(L);
}

void set_fn(lua_State* L, const char* name, lua_CFunction fn) {
	lua_pushstring(L, name);
	lua_pushcfunction(L, fn);
	lua_rawset(L, -3);
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_newtable(L);

	set_fn(L, "ach", lua_ach);
	set_fn(L, "boss", lua_boss);
	set_fn(L, "explore", lua_explore);
	set_fn(L, "final", lua_final);
	set_fn(L, "isBound", lua_is_bound);
	set_fn(L, "leave", lua_leave);
	set_fn(L, "logBindings", lua_log_bindings);
	set_fn(L, "people", lua_people);
	set_fn(L, "rich", lua_rich);
	set_fn(L, "richReputation", lua_rich_reputation);
	set_fn(L, "richResources", lua_rich_resources);
	set_fn(L, "unlockAll", lua_unlock_all);
	set_fn(L, "unlockAllAchievements", lua_unlock_all_achievements);
	set_fn(L, "xp", lua_xp);
	set_fn(L, "win", lua_win);
	set_fn(L, "kill", lua_kill);
	set_fn(L, "instantWin", lua_instant_win);
	set_fn(L, "timeTravel", lua_time_travel);
	set_fn(L, "cores", lua_cores);

	lua_setfield(L, -2, "console");
}

} // namespace dynamic::console
