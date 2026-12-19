#include "stdafx.h"
#include "default_patches.h"
#include "modules/reset_turn_count_label_enabled/patch.h"

#include <string>

namespace dynamic::default_patches {

namespace {

void append_failure(std::string& err, const char* name, const std::string& detail) {
	if (!err.empty()) {
		err += "; ";
	}
	err += name;
	err += ": ";
	err += detail;
}

} // namespace

bool apply(std::string& err) {
	err.clear();
	bool ok = true;

	std::string patchErr;
	if (reset_turn_count_label_enabled::ResetTurnCountLabelEnabled::instance().set_label_enabled(true, patchErr) == 0) {
		append_failure(err, "setResetTurnCountLabelEnabled", patchErr);
		ok = false;
	}

	return ok;
}

} // namespace dynamic::default_patches