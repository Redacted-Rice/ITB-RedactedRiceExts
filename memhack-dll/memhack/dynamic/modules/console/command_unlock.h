#ifndef DYNAMIC_CONSOLE_COMMAND_UNLOCK_H
#define DYNAMIC_CONSOLE_COMMAND_UNLOCK_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::console::command_unlock {

class CommandUnlock : public dynamic::Binding {
public:
	static CommandUnlock& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	int invoke_all(lua_State* L);
	int invoke_all_achievements(lua_State* L);

private:
	CommandUnlock() = default;
	std::uintptr_t unlockAllFn_ = 0;
	std::uintptr_t unlockAchFn_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::console::command_unlock

#endif
