#ifndef DYNAMIC_COMMON_NULL_RESOURCE_ANCHOR_H
#define DYNAMIC_COMMON_NULL_RESOURCE_ANCHOR_H

#include "../../binding_status.h"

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

void reset();

void bind(dynamic::BindingReport& report, lua_State* L = nullptr);

bool is_bound();

// Discover if needed, otherwise return the cached result.
Anchor get_anchor();

} // namespace dynamic::common::null_resource_anchor

#endif
