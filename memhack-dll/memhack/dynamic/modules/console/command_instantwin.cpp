#include "stdafx.h"
#include "command_instantwin.h"
#include "../common/layout.h"
#include "../../internal/scan/exe_scan.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"

#include <cstring>
#include "../../../safememory.h"

namespace dynamic::console::command_instantwin {

namespace {

bool match_instantwin(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	constexpr std::uint32_t kWindow = 0x60;
	std::uint32_t body = 0;
	if (!dynamic::scan::find_console_branch_body(exe, refRva, &body)) {
		return false;
	}
	if (!dynamic::scan::branch_contains_disp32(exe, body, kWindow, kBattleWinFlagDisp)) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	std::uint32_t store = 0;
	const std::uint8_t kFlagStore[4] = {
		static_cast<std::uint8_t>(kBattleWinFlagDisp),
		static_cast<std::uint8_t>(kBattleWinFlagDisp >> 8),
		static_cast<std::uint8_t>(kBattleWinFlagDisp >> 16),
		static_cast<std::uint8_t>(kBattleWinFlagDisp >> 24),
	};
	for (std::uint32_t i = 0; i + 4 <= kWindow; ++i) {
		if (std::memcmp(base + body + i, kFlagStore, 4) == 0) {
			store = body + i + 4;
			break;
		}
	}
	if (store == 0) {
		return false;
	}
	const std::uint32_t callSite = dynamic::scan::next_near_call_site(exe, store, store + 0x20u);
	if (callSite == 0) {
		return false;
	}
	const std::uint32_t handlerRva = exe_decode_near_call_rva(exe, callSite);
	if (handlerRva == 0) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "instantwin", match_instantwin, outHandlerFn, err, L, "instantwin");
}

} // namespace

CommandInstantWin& CommandInstantWin::instance() {
	static CommandInstantWin g_unit;
	return g_unit;
}

void CommandInstantWin::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandInstantWin::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_instantwin", discover);
}

bool CommandInstantWin::is_bound() const {
	return bound_;
}

void CommandInstantWin::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleInstantWin] bound handler=");
}

int CommandInstantWin::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "instantWin", "handler not_bound; refusing native call");
	}
	std::string err;
	void* battle = nullptr;
	if (!dynamic::common::game_objects::battle_object(L, &battle, err)) {
		return dynamic::console::lua_entry::push_fail(L, "instantWin", err);
	}
	void* mission = nullptr;
	if (!dynamic::common::game_objects::mission_object(L, &mission, err)) {
		return dynamic::console::lua_entry::push_fail(L, "instantWin", err);
	}
	auto* b = static_cast<std::uint8_t*>(battle);
	auto* flag = b + kBattleWinFlagDisp;
	if (!SafeMemory::is_access_allowed(flag, 1, true)) {
		return dynamic::console::lua_entry::push_fail(L, "instantWin", "battle+0x1904 not writable");
	}
	*flag = 1;
	if (!dynamic::guarded_fastcall_0(reinterpret_cast<void*>(fn_), mission)) {
		return dynamic::console::lua_entry::push_fail(L, "instantWin", dynamic::seh_fault_message("instantWin"));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_instantwin