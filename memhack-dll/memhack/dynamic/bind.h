#ifndef DYNAMIC_BIND_H
#define DYNAMIC_BIND_H

#include <string>

struct lua_State;

namespace dynamic {

bool bind(std::string& err, lua_State* L = nullptr);

bool is_lookup_resource_ptr_bound();

} // namespace dynamic

#endif