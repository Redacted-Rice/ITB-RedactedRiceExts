#include "stdafx.h"
#include "lua_functions.h"
#include "bind/bind.h"
#include "default_patches.h"
#include "internal/invoke/invoke_error.h"
#include "modules/common/lua_functions.h"
#include "modules/lookup_resource_ptr/lua_functions.h"
#include "modules/squad_disabled_ends_game/lua_functions.h"
#include "modules/reset_turn_count_label_enabled/lua_functions.h"
#include "modules/get_profile/lua_functions.h"
#include "modules/get_app/lua_functions.h"
#include "modules/console/lua_functions.h"
#include "../lua_helpers.h"
#include <string>

namespace {

int lua_bind(lua_State* L) {
	const dynamic::BindingReport report = dynamic::bind(L);
	lua_pushboolean(L, report.success() ? 1 : 0);
	if (!report.success()) {
		lua_pushstring(L, report.format_errors().c_str());
		return 2;
	}
	return 1;
}

int lua_apply_default_patches(lua_State* L) {
	std::string err;
	if (!dynamic::default_patches::apply(err)) {
		return dynamic::push_invoke_failure(L, err);
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace

void add_dynamic_functions(lua_State* L) {
	lua_rawset_cfunction(L, "bind", lua_bind);
	lua_rawset_cfunction(L, "applyDefaultPatches", lua_apply_default_patches);

	dynamic::common::add_lua_functions(L);
	dynamic::get_profile::add_lua_functions(L);
	dynamic::get_app::add_lua_functions(L);
	dynamic::lookup_resource_ptr::add_lua_functions(L);
	dynamic::squad_disabled_ends_game::add_lua_functions(L);
	dynamic::reset_turn_count_label_enabled::add_lua_functions(L);
	dynamic::console::add_lua_functions(L);
}