#ifndef DYNAMIC_GET_PROFILE_RESOLVE_H
#define DYNAMIC_GET_PROFILE_RESOLVE_H

#include "../../bind/interfaces.h"

#include <cstdint>
#include <string>

struct lua_State;

// Class for retrieving the C++ profile object from the game
// Lua exposed Profile but its a lua table not a userdata object
namespace dynamic::get_profile {

class GetProfile : public dynamic::Binding {
public:
	static GetProfile& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	std::uintptr_t fn() const;

	// Invokes bound getter with empty profile id. In theory we can pass a string
	// to get any profile but we don't have a use case for that so I did not
	// implement that
	static bool get_active_profile(void** outProfile, std::string& err);

private:
	GetProfile() = default;
	bool get_active_profile_impl(void** outProfile, std::string& err);
	std::uintptr_t fnVa_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::get_profile

#endif