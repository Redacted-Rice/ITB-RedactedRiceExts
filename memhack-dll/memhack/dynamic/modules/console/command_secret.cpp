#include "stdafx.h"
#include "command_secret.h"
#include "matchers.h"
#include "../common/layout.h"
#include "lua_entry.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../../internal/scan/branch_scan.h"
#include "../../internal/scan/exe_scan.h"
#include "../../internal/scan/xref_walk.h"
#include "../common/game_objects.h"

#include <vector>

namespace dynamic::console::command_secret {

namespace {

constexpr std::uint32_t kBranchHandlerSpan = 0x50u;

// Dev console does token compare, gate, act. Invoke act only
bool match_secret(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	const std::uint32_t dispatchFn = exe_guess_function_start_rva(exe, refRva);
	if (dispatchFn == 0) {
		return false;
	}
	if (!dynamic::scan::branch_contains_disp32(exe, dispatchFn, 0xA00u, kBattleWinFlagDisp)) {
		return false;
	}

	std::uint32_t body = 0;
	if (!dynamic::scan::find_console_branch_body(exe, refRva, &body)) {
		return false;
	}

	std::vector<std::uint32_t> seh;
	if (!dynamic::scan::collect_seh_callees_in_window(exe, body, kBranchHandlerSpan, &seh)) {
		return false;
	}

	if (seh.size() < 3) {
		return false;
	}

	out->handlerRva = seh.back();
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "secret", match_secret, outHandlerFn, err, L,
		"secret");
}

} // namespace

CommandSecret& CommandSecret::instance() {
	static CommandSecret g_unit;
	return g_unit;
}

void CommandSecret::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandSecret::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_secret", discover);
}

bool CommandSecret::is_bound() const {
	return bound_;
}

void CommandSecret::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleSecret] bound handler=");
}

int CommandSecret::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return lua_entry::push_fail(L, "secret", "handler not_bound; refusing native call");
	}
	std::string err;
	void* battle = nullptr;
	if (!dynamic::common::game_objects::battle_object(L, &battle, err)) {
		return lua_entry::push_fail(L, "secret", err);
	}
	if (!dynamic::guarded_fastcall_0(reinterpret_cast<void*>(fn_), battle)) {
		return lua_entry::push_fail(L, "secret", dynamic::seh_fault_message("secret"));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_secret