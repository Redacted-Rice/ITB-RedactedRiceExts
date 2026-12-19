#ifndef DYNAMIC_CONSOLE_COMMAND_SECRET_H
#define DYNAMIC_CONSOLE_COMMAND_SECRET_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_secret {

class CommandSecret : public dynamic::Binding {
public:
	static CommandSecret& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke(lua_State* L);

private:
	CommandSecret() = default;
	std::uintptr_t gateFn_ = 0;
	std::uintptr_t actFn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_secret

#endif