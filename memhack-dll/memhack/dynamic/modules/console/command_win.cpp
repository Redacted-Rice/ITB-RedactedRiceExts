#include "stdafx.h"
#include "command_win.h"
#include "../common/layout.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "console_branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../internal/scan/branch_scan.h"
#include "../../internal/scan/exe_scan.h"
#include "../../../safememory.h"

#include <cstdint>

namespace dynamic::console::command_win {

namespace {

namespace x86 = dynamic::scan::x86;

constexpr std::uint32_t kBranchWindow = 0x40;
constexpr std::uint32_t kTailWindow = 0x60;
constexpr std::uint32_t kKindDispSearchSpan = 0x20u;
constexpr std::uint8_t kJneRel32SecondOpcode = 0x85;

bool find_jne_tail(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* outTail) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	RvaRange window{};
	if (!clip_text_span(exe, pushRefRva, kBranchWindow, &window)) {
		return false;
	}
	for (std::uint32_t rva = window.begin; rva + x86::kJneRel32AfterTestAlAlInsnSize <= window.end; ++rva) {
		if (base[rva] != x86::kOpTest || base[rva + 1] != x86::kTestModrmAlAl) {
			continue;
		}
		if (base[rva + 2] != x86::kOpNearJccRel32 || base[rva + 3] != kJneRel32SecondOpcode) {
			return false;
		}
		std::int32_t rel = 0;
		if (!read_s32(reinterpret_cast<std::uintptr_t>(base + rva + 4), rel)) {
			return false;
		}
		const std::int64_t target =
			static_cast<std::int64_t>(rva) + static_cast<std::int64_t>(x86::kJneRel32AfterTestAlAlInsnSize) + rel;
		if (target <= 0 || target >= static_cast<std::int64_t>(exe.size)) {
			return false;
		}
		*outTail = static_cast<std::uint32_t>(target);
		return true;
	}
	return false;
}

bool match_win(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t tail = 0;
	if (!find_jne_tail(exe, refRva, &tail)) {
		return false;
	}
	if (!text_span_contains_disp32(exe, tail, kKindDispSearchSpan, kBattleWinKindDisp)) {
		return false;
	}
	RvaRange tailWindow{};
	if (!clip_text_span(exe, tail, kTailWindow, &tailWindow)) {
		return false;
	}
	const std::uint32_t callSite = dynamic::scan::next_near_call_site(exe, tailWindow.begin, tailWindow.end);
	if (callSite == 0) {
		return false;
	}
	const std::uint32_t handlerRva = exe_decode_near_call_rva(exe, callSite);
	if (handlerRva == 0) {
		return false;
	}
	if (!dynamic::scan::range_contains_disp32(exe, tailWindow, kBattleWinFlagDisp)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "win", match_win, outHandlerFn, err, L, "win");
}

} // namespace

CommandWin& CommandWin::instance() {
	static CommandWin g_unit;
	return g_unit;
}

void CommandWin::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandWin::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_win", discover);
}

bool CommandWin::is_bound() const {
	return bound_;
}

void CommandWin::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleWin] bound handler=");
}

int CommandWin::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "win", "handler not_bound; refusing native call");
	}
	std::string err;
	void* battle = nullptr;
	if (!dynamic::common::game_objects::battle_object(L, &battle, err)) {
		return dynamic::console::lua_entry::push_fail(L, "win", err);
	}
	auto* b = static_cast<std::uint8_t*>(battle);
	std::uint32_t kind = 0;
	if (!dynamic::common::game_objects::read_dword(b + kBattleWinKindDisp, &kind)) {
		return dynamic::console::lua_entry::push_fail(L, "win", "battle+0xFC8 not readable");
	}
	bool called = false;
	if (kind == kBattleWinKindExpected) {
		void* mission = nullptr;
		if (!dynamic::common::game_objects::mission_object(L, &mission, err)) {
			return dynamic::console::lua_entry::push_fail(L, "win", err);
		}
		if (!dynamic::guarded_thiscall_3(reinterpret_cast<void*>(fn_), mission, 0, 0, 0)) {
			return dynamic::console::lua_entry::push_fail(L, "win", dynamic::seh_fault_message("win"));
		}
		called = true;
	}
	auto* flag = b + kBattleWinFlagDisp;
	if (!SafeMemory::is_access_allowed(flag, 1, true)) {
		return dynamic::console::lua_entry::push_fail(L, "win", "battle+0x1904 not writable");
	}
	*flag = 1;
	lua_pushboolean(L, 1);
	lua_pushboolean(L, called ? 1 : 0);
	lua_pushinteger(L, static_cast<lua_Integer>(kind));
	return 3;
}

} // namespace dynamic::console::command_win