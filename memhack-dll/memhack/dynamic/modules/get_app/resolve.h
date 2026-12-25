#ifndef DYNAMIC_GET_APP_RESOLVE_H
#define DYNAMIC_GET_APP_RESOLVE_H

#include "../../bind/interfaces.h"

#include <cstdint>
#include <string>

struct lua_State;

// Discovered App* singleton slot; Lua has no App userdata.
namespace dynamic::get_app {

class GetApp : public dynamic::Binding {
public:
	static GetApp& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;

	std::uintptr_t slot_va() const;

	static bool get_app(std::uintptr_t* outApp, std::string& err);

private:
	GetApp() = default;
	bool get_app_impl(std::uintptr_t* outApp, std::string& err);

	std::uintptr_t slotVa_ = 0;
	bool bound_ = false;
};

} // namespace dynamic::get_app

#endif