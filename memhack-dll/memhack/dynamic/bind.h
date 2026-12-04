#ifndef DYNAMIC_BIND_H
#define DYNAMIC_BIND_H

#include "binding_status.h"

struct lua_State;

namespace dynamic {

BindingReport bind(lua_State* L = nullptr);

bool is_lookup_resource_ptr_bound();

} // namespace dynamic

#endif