#ifndef DYNAMIC_CONSOLE_COMMAND_CORES_H
#define DYNAMIC_CONSOLE_COMMAND_CORES_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_cores {

class CommandCores : public dynamic::Binding {
public:
	static CommandCores& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke(lua_State* L);

private:
	CommandCores() = default;
	std::uintptr_t fn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_cores

#endif