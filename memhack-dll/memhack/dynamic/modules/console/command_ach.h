#ifndef DYNAMIC_CONSOLE_COMMAND_ACH_H
#define DYNAMIC_CONSOLE_COMMAND_ACH_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_ach {

class CommandAch : public dynamic::Binding {
public:
	static CommandAch& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke(lua_State* L);

private:
	CommandAch() = default;
	std::uintptr_t addFn_ = 0;
	std::uintptr_t syncFn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_ach

#endif
