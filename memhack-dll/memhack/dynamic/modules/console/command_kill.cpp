#include "stdafx.h"
#include "command_kill.h"
#include "../common/layout.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../internal/scan/exe_scan.h"

#include <cstring>

namespace dynamic::console::command_kill {

namespace {

constexpr std::uint32_t kBodySpan = 0x40u;

constexpr std::uint8_t kKillHandlerPrefix[] = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x8B, 0xF1 };

bool match_kill_handler_prefix(const ExeImageInfo& exe, std::uint32_t rva) {
	if (!exe_rva_readable(exe, rva, sizeof(kKillHandlerPrefix))) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	return std::memcmp(base + rva, kKillHandlerPrefix, sizeof(kKillHandlerPrefix)) == 0;
}

// Battle branch: push imm8 kBattleKillStackArg then call kill handler (not SEH-matched).
bool match_kill(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t body = 0;
	if (!dynamic::scan::find_console_branch_body(exe, refRva, &body)) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t end = body + kBodySpan;
	for (std::uint32_t rva = body; rva + 3 < end; ++rva) {
		if (base[rva] != 0x6A || base[rva + 1] != kBattleKillStackArg) {
			continue;
		}
		for (std::uint32_t scan = rva + 2; scan + 5 <= end; ++scan) {
			if (base[scan] != 0xE8) {
				continue;
			}
			const std::uint32_t tgt = exe_decode_near_call_rva(exe, scan);
			if (tgt == 0 || !match_kill_handler_prefix(exe, tgt)) {
				continue;
			}
			out->handlerRva = tgt;
			return true;
		}
	}
	return false;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "kill", match_kill, outHandlerFn, err, L, "kill");
}

} // namespace

CommandKill& CommandKill::instance() {
	static CommandKill g_unit;
	return g_unit;
}

void CommandKill::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandKill::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_kill", discover);
}

bool CommandKill::is_bound() const {
	return bound_;
}

void CommandKill::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleKill] bound handler=");
}

int CommandKill::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "kill", "handler not_bound; refusing native call");
	}
	std::string err;
	void* mission = nullptr;
	if (!dynamic::common::game_objects::mission_object(L, &mission, err)) {
		return dynamic::console::lua_entry::push_fail(L, "kill", err);
	}
	if (!dynamic::guarded_thiscall_1(reinterpret_cast<void*>(fn_), mission, kBattleKillStackArg)) {
		return dynamic::console::lua_entry::push_fail(L, "kill", dynamic::seh_fault_message("kill"));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_kill