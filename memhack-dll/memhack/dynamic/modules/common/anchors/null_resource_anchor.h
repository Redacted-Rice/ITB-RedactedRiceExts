#ifndef DYNAMIC_COMMON_NULL_RESOURCE_ANCHOR_H
#define DYNAMIC_COMMON_NULL_RESOURCE_ANCHOR_H

#include "../../../bind/interfaces.h"

#include <cstdint>

struct lua_State;

namespace dynamic::common::null_resource_anchor {

// nullResource.png xrefs -> init fn + resource resolver.
struct Anchor {
	bool ok = false;
	std::uintptr_t initFn = 0;
	std::uintptr_t resolverFn = 0;
	std::uintptr_t imageBase = 0;
};

class NullResourceAnchor : public dynamic::AnchorBinding<Anchor> {
public:
	static NullResourceAnchor& instance();

	void reset() override;
	void bind(dynamic::BindingReport& report, lua_State* L = nullptr) override;
	bool is_bound() const override;
	void log_bound_sites(lua_State* L) const override;
	Anchor get_anchor() override;

private:
	NullResourceAnchor() = default;
};

} // namespace dynamic::common::null_resource_anchor

#endif
