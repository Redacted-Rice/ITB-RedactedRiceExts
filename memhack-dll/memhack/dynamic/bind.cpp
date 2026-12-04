#include "stdafx.h"
#include "bind.h"
#include "lookup_resource_ptr/resolve.h"

namespace dynamic {

bool bind(std::string& err, lua_State* L) {
	return lookup_resource_ptr::bind(err, L);
}

bool is_lookup_resource_ptr_bound() {
	return lookup_resource_ptr::is_bound();
}

} // namespace dynamic