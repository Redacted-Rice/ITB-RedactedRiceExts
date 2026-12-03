#ifndef LOOKUP_RESOURCE_PTR_H
#define LOOKUP_RESOURCE_PTR_H

#include <cstdint>
#include <string>

struct lua_State;

struct ResourceLookupSites {
	uintptr_t lookupFn = 0;
	uintptr_t initAddr = 0;
	uintptr_t mapContext = 0;
	uintptr_t stringAssign = 0;
};

bool bind_resource_lookup(std::string& err, lua_State* L = nullptr);

const ResourceLookupSites* resource_lookup_bound_sites();

void resource_lookup_log_bound_sites(lua_State* L);

uintptr_t lookup_resource_ptr_internal(lua_State* L, const char* path);

#endif