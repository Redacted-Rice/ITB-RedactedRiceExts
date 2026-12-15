#include "stdafx.h"
#include "bind.h"
#include "interfaces.h"
#include "../modules/common/anchors/null_resource_anchor.h"
#include "../modules/common/anchors/ach_command_anchor.h"
#include "../modules/common/string_ctor.h"
#include "../modules/get_profile/resolve.h"
#include "../modules/get_app/resolve.h"
#include "../modules/lookup_resource_ptr/resolve.h"
#include "../modules/console/console.h"
#include "../modules/squad_disabled_ends_game/patch.h"
#include "../modules/reset_turn_count_label_enabled/patch.h"

namespace dynamic {

BindingReport bind(lua_State* L) {
	BindingReport report;

	Binding* bindings[] = {
		// common anchors
		&common::null_resource_anchor::NullResourceAnchor::instance(),
		&common::ach_command_anchor::AchCommandAnchor::instance(),

		// common functions
		&common::string_ctor::StringCtor::instance(),

		// exposed functions/function orchestrators
		&get_profile::GetProfile::instance(),
		&get_app::GetApp::instance(),
		&lookup_resource_ptr::LookupResourcePtr::instance(),
		&squad_disabled_ends_game::SquadDisabledEndsGame::instance(),
		&reset_turn_count_label_enabled::ResetTurnCountLabelEnabled::instance(),
		&console::Console::instance(),
	};

	for (Binding* binding : bindings) {
		binding->reset();
	}
	for (Binding* binding : bindings) {
		binding->bind(report, L);
	}

	return report;
}

} // namespace dynamic
