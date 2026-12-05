#pragma once

#include <string>

struct lua_State;

namespace dynamic::console::utils {

void log_discovered_command(lua_State* L, const char* command, const std::string& detail);

} // namespace dynamic::console::utils