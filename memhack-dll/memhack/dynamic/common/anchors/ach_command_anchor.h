#ifndef DYNAMIC_COMMON_ACH_COMMAND_ANCHOR_H
#define DYNAMIC_COMMON_ACH_COMMAND_ANCHOR_H

#include "../../binding_status.h"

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

void reset();

void bind(dynamic::BindingReport& report, lua_State* L = nullptr);

bool is_bound();

// Discover if needed, otherwise return the cached result.
Anchor get_anchor();

} // namespace dynamic::common::ach_command_anchor

#endif
