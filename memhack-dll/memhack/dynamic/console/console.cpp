#include "stdafx.h"
#include "console.h"
#include "command_explore.h"
#include "command_rich.h"
#include "command_ach.h"
#include "../common/game_profile_getter.h"
#include "../../log.h"

#include <sstream>

namespace dynamic::console {

Console& Console::instance() {
	static Console g_console;
	return g_console;
}

void Console::reset() {
	bound_ = false;
	command_explore::CommandExplore::instance().reset();
	command_rich::CommandRich::instance().reset();
	command_ach::CommandAch::instance().reset();
}

void Console::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}

	command_explore::CommandExplore::instance().bind(report, L);
	command_rich::CommandRich::instance().bind(report, L);
	command_ach::CommandAch::instance().bind(report, L);

	if (!command_explore::CommandExplore::instance().is_bound()
	    && !command_rich::CommandRich::instance().is_bound()
	    && !command_ach::CommandAch::instance().is_bound()) {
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
	msg << "[Console] bound explore=" << command_explore::CommandExplore::instance().is_bound()
	    << " rich=" << command_rich::CommandRich::instance().is_bound()
	    << " ach=" << command_ach::CommandAch::instance().is_bound();
	log(L, msg.str());
}

void log_discovered_command(lua_State* L, const char* command, const std::string& detail) {
	if (!L || detail.empty()) {
		return;
	}
	log(L, std::string("[Console] ") + command + " discovered (" + detail + ")");
}

} // namespace dynamic::console
