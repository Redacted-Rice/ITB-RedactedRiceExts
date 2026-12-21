#include "stdafx.h"
#include "command_instantwin.h"
#include "../common/layout.h"
#include "../../internal/scan/exe_scan.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "console_branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../internal/scan/branch_scan.h"

#include "../../../safememory.h"

namespace dynamic::console::command_instantwin {

namespace {

namespace x86 = dynamic::scan::x86;

constexpr std::uint32_t kBodyScanSpan = 0x60u;
constexpr std::uint32_t kNearCallSearchAfterStoreSpan = 0x20u;

bool match_instantwin(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t body = 0;
	if (!find_branch_body(exe, refRva, &body)) {
		return false;
	}
	RvaRange bodyWindow{};
	if (!clip_text_span(exe, body, kBodyScanSpan, &bodyWindow)) {
		return false;
	}
	if (!dynamic::scan::range_contains_disp32(exe, bodyWindow, kBattleWinFlagDisp)) {
		return false;
	}
	const std::uint32_t flagRva = dynamic::scan::range_find_u32_le_rva(exe, bodyWindow, kBattleWinFlagDisp);
	const std::uint32_t store = flagRva != 0 ? (flagRva + x86::kImm32Size) : 0u;
	if (store == 0) {
		return false;
	}
	if (store + x86::kMinRangeSpanNearCall > bodyWindow.end) {
		return false;
	}
	const std::uint32_t searchEnd = (store + kNearCallSearchAfterStoreSpan < bodyWindow.end)
		? (store + kNearCallSearchAfterStoreSpan)
		: bodyWindow.end;
	const std::uint32_t callSite = dynamic::scan::next_near_call_site(exe, store, searchEnd);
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