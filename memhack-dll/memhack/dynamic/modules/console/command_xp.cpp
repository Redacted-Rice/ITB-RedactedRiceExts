#include "stdafx.h"
#include "command_xp.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "console_branch_scan.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
namespace dynamic::console::command_xp {

namespace {

namespace x86 = dynamic::scan::x86;

constexpr std::uint32_t kXpBranchScanSpan = 0x180u;

bool match_xp(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t branch = 0;
	if (!find_branch_body(exe, refRva, &branch)) {
		return false;
	}

	// Gameplay path: atoi result in eax, then `push eax; call give_xp` (callee pops 4).
	std::uint32_t tgt = 0;
	if (!text_span_find_near_call_after_push_reg(exe, branch, kXpBranchScanSpan, x86::kOpPushEax, true, &tgt)) {
		return false;
	}
	out->handlerRva = tgt;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "xp", match_xp, outHandlerFn, err, L, "xp");
}

} // namespace

CommandXp& CommandXp::instance() {
	static CommandXp g_unit;
	return g_unit;
}

void CommandXp::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandXp::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_xp", discover);
}

bool CommandXp::is_bound() const {
	return bound_;
}

void CommandXp::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleXp] bound handler=");
}

int CommandXp::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "xp", "handler not_bound; refusing native call");
	}

	const lua_Integer amount = luaL_checkinteger(L, 1);
	if (amount <= 0 || amount > 1000) {
		return dynamic::console::lua_entry::push_fail(L, "xp", "amount must be 1..1000");
	}

	if (!dynamic::guarded_stdcall_1(reinterpret_cast<void*>(fn_), static_cast<std::uint32_t>(amount))) {
		return dynamic::console::lua_entry::push_fail(L, "xp", dynamic::seh_fault_message("xp"));
	}

	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_xp
