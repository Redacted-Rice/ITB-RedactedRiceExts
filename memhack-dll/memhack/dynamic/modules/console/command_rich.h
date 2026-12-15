#ifndef DYNAMIC_CONSOLE_COMMAND_RICH_H
#define DYNAMIC_CONSOLE_COMMAND_RICH_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_rich {

class CommandRich : public dynamic::Binding {
public:
	static CommandRich& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke(lua_State* L);
	int invoke_resources(lua_State* L);
	int invoke_reputation(lua_State* L);

private:
	CommandRich() = default;
	std::uintptr_t resourcesFn_ = 0;
	std::uintptr_t reputationFn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_rich

#endif
