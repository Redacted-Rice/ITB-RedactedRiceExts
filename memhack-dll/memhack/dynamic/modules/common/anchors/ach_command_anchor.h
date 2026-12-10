#ifndef DYNAMIC_COMMON_ACH_COMMAND_ANCHOR_H
#define DYNAMIC_COMMON_ACH_COMMAND_ANCHOR_H

#include "../../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::common::ach_command_anchor {

// "ach" console command xrefs -> add/sync handlers + profile getter.
struct Anchor {
	bool ok = false;
	std::uintptr_t addFn = 0;
	std::uintptr_t syncFn = 0;
	std::uintptr_t profileGetterFn = 0;
};

class AchCommandAnchor : public dynamic::AnchorBinding<Anchor> {
public:
	static AchCommandAnchor& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	Anchor get_anchor() override;

private:
	AchCommandAnchor() = default;
};

} // namespace dynamic::common::ach_command_anchor

#endif
