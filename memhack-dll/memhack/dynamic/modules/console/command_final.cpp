#include "stdafx.h"
#include "command_final.h"
#include "../common/layout.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "console_branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../../safememory.h"

namespace dynamic::console::command_final {

namespace {

constexpr std::uint32_t kRefFinalFlagSpan = 0x220u;
constexpr std::uint32_t kHandlerFinalFlagSpan = 0x200u;

bool match_final(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);
	std::uint32_t handlerRva = 0;
	if (!dynamic::console::search_map_handler_loose(exe, refRva, &handlerRva)) {
		return false;
	}
	if (!text_span_contains_disp32(exe, refRva, kRefFinalFlagSpan, kExploreMapFinalFlagDisp)
	    && !text_span_contains_disp32(exe, handlerRva, kHandlerFinalFlagSpan, kExploreMapFinalFlagDisp)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "final", match_final, outHandlerFn, err, L, "final");
}

} // namespace

CommandFinal& CommandFinal::instance() {
	static CommandFinal g_unit;
	return g_unit;
}

void CommandFinal::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandFinal::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_final", discover);
}

bool CommandFinal::is_bound() const {
	return bound_;
}

void CommandFinal::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleFinal] bound handler=");
}

int CommandFinal::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "final", "handler not_bound; refusing native call");
	}

	std::string err;
	std::uint8_t* map = nullptr;
	if (!dynamic::common::game_objects::explore_map(L, &map, err)) {
		return dynamic::console::lua_entry::push_fail(L, "final", err);
	}

	auto* flag = map + kExploreMapFinalFlagDisp;
	if (!SafeMemory::is_access_allowed(flag, 1, true)) {
		return dynamic::console::lua_entry::push_fail(L, "final", "ExploreMap+0x5340 is not writable; refusing native call");
	}
	*flag = 1;

	if (!dynamic::guarded_thiscall_0(reinterpret_cast<void*>(fn_), map)) {
		return dynamic::console::lua_entry::push_fail(L, "final", dynamic::seh_fault_message("final"));
	}

	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_final
