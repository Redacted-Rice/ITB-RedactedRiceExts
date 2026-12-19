#include "stdafx.h"
#include "lua_functions.h"
#include "console.h"
#include "command_ach.h"
#include "command_boss.h"
#include "command_explore.h"
#include "command_final.h"
#include "command_leave.h"
#include "command_unlock.h"
#include "command_xp.h"
#include "command_win.h"
#include "command_kill.h"
#include "command_instantwin.h"
#include "command_timetravel.h"
#include "command_secret.h"
#include "../../../lua_helpers.h"

namespace dynamic::console {

void add_lua_functions(lua_State* L) {
	lua_newtable(L);
	lua_rawset_cfunction(L, "logBindings", lua_singleton_log_bindings<Console>);
	lua_rawset_cfunction(L, "isBound", lua_singleton_is_bound<Console>);

	lua_rawset_cfunction(L, "ach", lua_singleton_member<command_ach::CommandAch, &command_ach::CommandAch::invoke>);
	lua_rawset_cfunction(L, "isAchBound", lua_singleton_is_bound<command_ach::CommandAch>);

	lua_rawset_cfunction(L, "boss", lua_singleton_member<command_boss::CommandBoss, &command_boss::CommandBoss::invoke>);
	lua_rawset_cfunction(L, "isBossBound", lua_singleton_is_bound<command_boss::CommandBoss>);

	lua_rawset_cfunction(L, "explore", lua_singleton_member<command_explore::CommandExplore, &command_explore::CommandExplore::invoke>);
	lua_rawset_cfunction(L, "isExploreBound", lua_singleton_is_bound<command_explore::CommandExplore>);

	lua_rawset_cfunction(L, "final", lua_singleton_member<command_final::CommandFinal, &command_final::CommandFinal::invoke>);
	lua_rawset_cfunction(L, "isFinalBound", lua_singleton_is_bound<command_final::CommandFinal>);
	
	lua_rawset_cfunction(L, "leave", lua_singleton_member<command_leave::CommandLeave, &command_leave::CommandLeave::invoke>);
	lua_rawset_cfunction(L, "isLeaveBound", lua_singleton_is_bound<command_leave::CommandLeave>);

	lua_rawset_cfunction(L, "unlockAll", lua_singleton_member<command_unlock::CommandUnlock, &command_unlock::CommandUnlock::invoke_all>);
	lua_rawset_cfunction(L, "isUnlockAllBound", lua_singleton_is_bound<command_unlock::CommandUnlock>);

	lua_rawset_cfunction(L, "unlockAllAchievements", lua_singleton_member<command_unlock::CommandUnlock, &command_unlock::CommandUnlock::invoke_all_achievements>);
	lua_rawset_cfunction(L, "isUnlockAllAchievementsBound", lua_singleton_is_bound<command_unlock::CommandUnlock>);

	lua_rawset_cfunction(L, "xp", lua_singleton_member<command_xp::CommandXp, &command_xp::CommandXp::invoke>);
	lua_rawset_cfunction(L, "isXpBound", lua_singleton_is_bound<command_xp::CommandXp>);

	lua_rawset_cfunction(L, "win", lua_singleton_member<command_win::CommandWin, &command_win::CommandWin::invoke>);
	lua_rawset_cfunction(L, "isWinBound", lua_singleton_is_bound<command_win::CommandWin>);

	lua_rawset_cfunction(L, "kill", lua_singleton_member<command_kill::CommandKill, &command_kill::CommandKill::invoke>);
	lua_rawset_cfunction(L, "isKillBound", lua_singleton_is_bound<command_kill::CommandKill>);

	lua_rawset_cfunction(L, "instantWin", lua_singleton_member<command_instantwin::CommandInstantWin, &command_instantwin::CommandInstantWin::invoke>);
	lua_rawset_cfunction(L, "isInstantWinBound", lua_singleton_is_bound<command_instantwin::CommandInstantWin>);

	lua_rawset_cfunction(L, "timeTravel", lua_singleton_member<command_timetravel::CommandTimeTravel, &command_timetravel::CommandTimeTravel::invoke>);
	lua_rawset_cfunction(L, "isTimeTravelBound", lua_singleton_is_bound<command_timetravel::CommandTimeTravel>);

	lua_rawset_cfunction(L, "secret", lua_singleton_member<command_secret::CommandSecret, &command_secret::CommandSecret::invoke>);
	lua_rawset_cfunction(L, "isSecretBound", lua_singleton_is_bound<command_secret::CommandSecret>);

	lua_setfield(L, -2, "console");
}

} // namespace dynamic::console