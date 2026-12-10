#ifndef DYNAMIC_CONSOLE_COMMAND_KILL_H
#define DYNAMIC_CONSOLE_COMMAND_KILL_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_kill {

class CommandKill : public dynamic::Binding {
public:
	static CommandKill& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke(lua_State* L);

private:
	CommandKill() = default;
	std::uintptr_t fn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_kill

#endif