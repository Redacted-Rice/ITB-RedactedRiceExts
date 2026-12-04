#ifndef DYNAMIC_CONSOLE_H
#define DYNAMIC_CONSOLE_H

#include "../binding_status.h"

#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic::console {

struct Sites {
	std::uintptr_t exploreHandlerFn = 0;
	std::uintptr_t richResourcesFn = 0;
	std::uintptr_t richReputationFn = 0;
	std::uintptr_t achAddFn = 0;
	std::uintptr_t achSyncFn = 0;
};

void bind(dynamic::BindingReport& report, lua_State* L = nullptr);

bool is_bound();

const Sites* sites();

void log_bound_sites(lua_State* L);
void log_discovered_command(lua_State* L, const char* command, const std::string& detail);

} // namespace dynamic::console

#endif