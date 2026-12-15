#include "stdafx.h"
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
#include "../../../log.h"

#include <sstream>

namespace dynamic::console {

Console& Console::instance() {
	static Console g_console;
	return g_console;
}

void Console::reset() {
	bound_ = false;
	command_ach::CommandAch::instance().reset();
	command_boss::CommandBoss::instance().reset();
	command_explore::CommandExplore::instance().reset();
	command_final::CommandFinal::instance().reset();
	command_leave::CommandLeave::instance().reset();
	command_people::CommandPeople::instance().reset();
	command_rich::CommandRich::instance().reset();
	command_unlock::CommandUnlock::instance().reset();
	command_xp::CommandXp::instance().reset();
	command_win::CommandWin::instance().reset();
	command_kill::CommandKill::instance().reset();
	command_instantwin::CommandInstantWin::instance().reset();
	command_timetravel::CommandTimeTravel::instance().reset();
	command_cores::CommandCores::instance().reset();
}

void Console::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}

	command_ach::CommandAch::instance().bind(report, L);
	command_boss::CommandBoss::instance().bind(report, L);
	command_explore::CommandExplore::instance().bind(report, L);
	command_final::CommandFinal::instance().bind(report, L);
	command_leave::CommandLeave::instance().bind(report, L);
	command_people::CommandPeople::instance().bind(report, L);
	command_rich::CommandRich::instance().bind(report, L);
	command_unlock::CommandUnlock::instance().bind(report, L);
	command_xp::CommandXp::instance().bind(report, L);
	command_win::CommandWin::instance().bind(report, L);
	command_kill::CommandKill::instance().bind(report, L);
	command_instantwin::CommandInstantWin::instance().bind(report, L);
	command_timetravel::CommandTimeTravel::instance().bind(report, L);
	command_cores::CommandCores::instance().bind(report, L);

	if (!command_ach::CommandAch::instance().is_bound()
	    && !command_win::CommandWin::instance().is_bound()
	    && !command_kill::CommandKill::instance().is_bound()
	    && !command_instantwin::CommandInstantWin::instance().is_bound()
	    && !command_timetravel::CommandTimeTravel::instance().is_bound()
	    && !command_cores::CommandCores::instance().is_bound()
	    && !command_boss::CommandBoss::instance().is_bound()
	    && !command_explore::CommandExplore::instance().is_bound()
	    && !command_final::CommandFinal::instance().is_bound()
	    && !command_leave::CommandLeave::instance().is_bound()
	    && !command_people::CommandPeople::instance().is_bound()
	    && !command_rich::CommandRich::instance().is_bound()
	    && !command_unlock::CommandUnlock::instance().is_bound()
	    && !command_xp::CommandXp::instance().is_bound()) {
		return;
	}

	bound_ = true;
}

bool Console::is_bound() const {
	return bound_;
}

void Console::log_bound_sites(lua_State* L) const {
	if (!bound_ || !L) {
		return;
	}
	std::ostringstream msg;
	msg << "[Console] bound"
	    << " ach=" << command_ach::CommandAch::instance().is_bound()
	    << " boss=" << command_boss::CommandBoss::instance().is_bound()
	    << " explore=" << command_explore::CommandExplore::instance().is_bound()
	    << " final=" << command_final::CommandFinal::instance().is_bound()
	    << " leave=" << command_leave::CommandLeave::instance().is_bound()
	    << " people=" << command_people::CommandPeople::instance().is_bound()
	    << " rich=" << command_rich::CommandRich::instance().is_bound()
	    << " unlock=" << command_unlock::CommandUnlock::instance().is_bound()
	    << " xp=" << command_xp::CommandXp::instance().is_bound()
	    << " win=" << command_win::CommandWin::instance().is_bound()
	    << " kill=" << command_kill::CommandKill::instance().is_bound()
	    << " instantwin=" << command_instantwin::CommandInstantWin::instance().is_bound()
	    << " time_travel=" << command_timetravel::CommandTimeTravel::instance().is_bound()
	    << " cores=" << command_cores::CommandCores::instance().is_bound();
	log(L, msg.str());
	command_win::CommandWin::instance().log_bound_sites(L);
	command_kill::CommandKill::instance().log_bound_sites(L);
	command_instantwin::CommandInstantWin::instance().log_bound_sites(L);
	command_timetravel::CommandTimeTravel::instance().log_bound_sites(L);
	command_cores::CommandCores::instance().log_bound_sites(L);
}

void log_discovered_command(lua_State* L, const char* command, const std::string& detail) {
	if (!L || detail.empty()) {
		return;
	}
	log(L, std::string("[Console] ") + command + " discovered (" + detail + ")");
}

} // namespace dynamic::console
