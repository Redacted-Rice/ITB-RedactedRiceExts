#include "stdafx.h"
#include "log_discover.h"
#include "../../../log.h"

namespace dynamic::console::utils {

void log_discovered_command(lua_State* L, const char* command, const std::string& detail) {
	if (!L || detail.empty()) {
		return;
	}
	log(L, std::string("[Console] ") + command + " discovered (" + detail + ")");
}

} // namespace dynamic::console::utils