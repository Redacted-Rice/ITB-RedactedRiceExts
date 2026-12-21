#include "stdafx.h"
#include "command_secret.h"
#include "../common/layout.h"
#include "lua_entry.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "console_branch_scan.h"
#include "../../internal/scan/exe_scan.h"
#include "../../internal/scan/xref_walk.h"
#include "../common/game_objects.h"
#include "../../../process.h"

namespace dynamic::console::command_secret {

namespace {

constexpr std::uint32_t kDispatchFnBodyScanSpan = 0xA00u;
constexpr std::uint32_t kBranchHandlerSpan = 0x50u;
constexpr std::uint32_t kMaxBytesAfterGateCall = 0x20u;
constexpr std::uint32_t kGateBodyScan = 0x120u;
constexpr std::uint32_t kActBodyScan = 0x200u;

struct SecretHandlerMatch {
	std::uint32_t gateRva = 0;
	std::uint32_t actRva = 0;
};

// Dev console SEH gate call, u8 test, SEH act call on board this.
bool match_secret(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<SecretHandlerMatch*>(result);

	const std::uint32_t dispatchFn = exe_guess_function_start_rva(exe, refRva);
	if (dispatchFn == 0) {
		return false;
	}
	if (!text_span_contains_disp32(exe, dispatchFn, kDispatchFnBodyScanSpan, kBattleWinFlagDisp)) {
		return false;
	}

	std::uint32_t body = 0;
	if (!find_branch_body(exe, refRva, &body)) {
		return false;
	}

	std::uint32_t gateRva = 0;
	std::uint32_t actRva = 0;
	if (!text_span_find_seh_call_pair_after_test_al(exe, body, kBranchHandlerSpan, kMaxBytesAfterGateCall, &gateRva,
	        &actRva)) {
		return false;
	}
	if (!text_span_contains_disp32(exe, gateRva, kGateBodyScan, kBattleSecretGateFieldDisp)
	    || !text_span_contains_disp32(exe, actRva, kActBodyScan, kBattleSecretCompleteDisp)) {
		return false;
	}

	out->gateRva = gateRva;
	out->actRva = actRva;
	return true;
}

} // namespace

CommandSecret& CommandSecret::instance() {
	static CommandSecret g_unit;
	return g_unit;
}

void CommandSecret::reset() {
	gateFn_ = 0;
	actFn_ = 0;
	bound_ = false;
}

void CommandSecret::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}
	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure("console_secret", DiscoveryStage::Exe, "no_process");
		return;
	}
	SecretHandlerMatch match{};
	DiscoveryError err{};
	if (!dynamic::xref_walk::walk_string_command(image, "secret", match_secret, &match, err)) {
		report.add_failure("console_secret", err.stage, err.code, std::string("secret ") + err.detail);
		return;
	}
	gateFn_ = exe_rva_to_va(image, match.gateRva);
	actFn_ = exe_rva_to_va(image, match.actRva);
	bound_ = true;
}

bool CommandSecret::is_bound() const {
	return bound_;
}

void CommandSecret::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, gateFn_, "[ConsoleSecret] bound gate=");
	dynamic::discovery::log_handler_site(L, bound_, actFn_, "[ConsoleSecret] bound act=");
}

int CommandSecret::invoke(lua_State* L) {
	if (!bound_ || gateFn_ == 0 || actFn_ == 0) {
		return lua_entry::push_fail(L, "secret", "handler not_bound; refusing native call");
	}
	std::string err;
	void* battle = nullptr;
	if (!dynamic::common::game_objects::battle_object(L, &battle, err)) {
		return lua_entry::push_fail(L, "secret", err);
	}

	std::uint8_t allowed = 0;
	if (!dynamic::guarded_fastcall_u8(reinterpret_cast<void*>(gateFn_), battle, &allowed)) {
		return lua_entry::push_fail(L, "secret", dynamic::seh_fault_message("secret gate"));
	}
	if (allowed == 0) {
		lua_pushboolean(L, 1);
		return 1;
	}
	if (!dynamic::guarded_fastcall_0(reinterpret_cast<void*>(actFn_), battle)) {
		return lua_entry::push_fail(L, "secret", dynamic::seh_fault_message("secret act"));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_secret