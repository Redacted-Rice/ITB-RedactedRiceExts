#include "stdafx.h"
#include "bind.h"
#include "lookup_resource_ptr/resolve.h"

namespace dynamic {

BindingReport bind(lua_State* L) {
	BindingReport report;

	lookup_resource_ptr::bind(report, L);

	return report;
}

bool is_lookup_resource_ptr_bound() {
	return lookup_resource_ptr::is_bound();
}

} // namespace dynamic