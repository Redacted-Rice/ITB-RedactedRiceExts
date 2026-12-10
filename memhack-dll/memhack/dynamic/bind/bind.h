#ifndef DYNAMIC_BIND_H
#define DYNAMIC_BIND_H

#include "binding_status.h"

struct lua_State;

namespace dynamic {

BindingReport bind(lua_State* L = nullptr);

} // namespace dynamic

#endif