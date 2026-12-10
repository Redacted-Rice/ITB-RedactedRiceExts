#ifndef DYNAMIC_COMMON_GAME_PROFILE_GETTER_H
#define DYNAMIC_COMMON_GAME_PROFILE_GETTER_H

#include "../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

// Profile in Lua is a table not a userdata object. We have to search
// and bind the C++ object
namespace dynamic::common::game_profile_getter {

class GameProfileGetter : public dynamic::Binding {
public:
	static GameProfileGetter& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	std::uintptr_t fn() const;

private:
	GameProfileGetter() = default;
	std::uintptr_t fnVa_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::common::game_profile_getter

#endif