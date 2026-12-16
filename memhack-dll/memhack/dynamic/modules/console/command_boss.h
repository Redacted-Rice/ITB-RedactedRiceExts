#ifndef DYNAMIC_CONSOLE_COMMAND_BOSS_H
#define DYNAMIC_CONSOLE_COMMAND_BOSS_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_boss {

class CommandBoss : public dynamic::Binding {
public:
	static CommandBoss& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke(lua_State* L);

private:
	CommandBoss() = default;
	std::uintptr_t fn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_boss

#endif
