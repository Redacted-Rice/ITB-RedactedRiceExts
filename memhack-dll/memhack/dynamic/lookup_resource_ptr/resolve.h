#ifndef LOOKUP_RESOURCE_PTR_RESOLVE_H
#define LOOKUP_RESOURCE_PTR_RESOLVE_H

#include "../binding_status.h"

#include <cstdint>
#include <string>

struct lua_State;

namespace lookup_resource_ptr {

struct Sites {
	uintptr_t lookupFn = 0;
	uintptr_t initAddr = 0;
	uintptr_t mapContext = 0;
	uintptr_t stringAssign = 0;
};

void bind(dynamic::BindingReport& report, lua_State* L = nullptr);

bool is_bound();

const Sites* bound_sites();

void log_bound_sites(lua_State* L);

uintptr_t by_path(lua_State* L, const char* path);

} // namespace lookup_resource_ptr

#endif