#ifndef DYNAMIC_CONSOLE_H
#define DYNAMIC_CONSOLE_H

#include "../../bind/interfaces.h"

#include <string>

struct lua_State;

namespace dynamic::console {

class Console : public dynamic::Binding {
public:
	static Console& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;

private:
	Console() = default;
	bool bound_ = false;
};

void log_discovered_command(lua_State* L, const char* command, const std::string& detail);

} // namespace dynamic::console

#endif
