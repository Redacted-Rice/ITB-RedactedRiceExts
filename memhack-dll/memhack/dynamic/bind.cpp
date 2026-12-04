#include "stdafx.h"
#include "bind.h"
#include "common/anchors/null_resource_anchor.h"
#include "common/anchors/ach_command_anchor.h"
#include "common/string_ctor.h"
#include "common/game_profile_getter.h"
#include "lookup_resource_ptr/resolve.h"
#include "console/console.h"

namespace dynamic {

BindingReport bind(lua_State* L) {
	BindingReport report;

	// Reset anchors
	common::null_resource_anchor::reset();
	common::string_ctor::reset();

	// Reset common
	common::ach_command_anchor::reset();

	// Reset exposed functions
	common::game_profile_getter::reset();

	// Bind anchors (technically option with current steup but doesn't hurt)
	common::null_resource_anchor::bind(report, L);
	common::string_ctor::bind(report, L);

	// Bind common
	common::ach_command_anchor::bind(report, L);
	common::game_profile_getter::bind(report, L);

	// Bind exposed functions
	lookup_resource_ptr::bind(report, L);
	console::bind(report, L);

	return report;
}

bool is_lookup_resource_ptr_bound() {
	return lookup_resource_ptr::is_bound();
}

} // namespace dynamic
