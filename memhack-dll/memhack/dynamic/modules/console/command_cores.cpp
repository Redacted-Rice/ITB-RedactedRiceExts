#include "stdafx.h"
#include "command_cores.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "../../internal/scan/branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../common/game_objects.h"
#include "../../internal/scan/exe_scan.h"

#include <cstring>
#include <vector>

namespace dynamic::console::command_cores {

namespace {

// Islands gameplay-console path (FUN_0065c1a0): grant-cores handler entry.
constexpr std::uint8_t kCoresHandlerPrefix[] = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x8B, 0xD9, 0x8B,
	0xC7 };

constexpr std::uint32_t kRefScanSpan = 0xC0u;
constexpr std::uint32_t kDefaultCoresAmount = 3u;

bool match_cores_handler_prefix(const ExeImageInfo& exe, std::uint32_t rva) {
	if (!exe_rva_readable(exe, rva, sizeof(kCoresHandlerPrefix))) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	return std::memcmp(base + rva, kCoresHandlerPrefix, sizeof(kCoresHandlerPrefix)) == 0;
}

bool find_cores_handler_near_ref(const ExeImageInfo& exe, std::uint32_t refRva, std::uint32_t* handlerRva) {
	std::vector<std::uint32_t> callees;
	if (!dynamic::scan::collect_near_callees_in_window(exe, refRva, kRefScanSpan, &callees)) {
		return false;
	}
	for (const std::uint32_t tgt : callees) {
		if (match_cores_handler_prefix(exe, tgt)) {
			*handlerRva = tgt;
			return true;
		}
	}
	return false;
}

bool match_cores(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t handlerRva = 0;
	if (find_cores_handler_near_ref(exe, refRva, &handlerRva)) {
		out->handlerRva = handlerRva;
		return true;
	}

	std::uint32_t branch = 0;
	if (!dynamic::scan::find_console_branch_body(exe, refRva, &branch)) {
		return false;
	}
	if (!find_cores_handler_near_ref(exe, branch, &handlerRva)) {
		return false;
	}
	out->handlerRva = handlerRva;
	return true;
}

bool discover(const ExeImageInfo& exe, std::uintptr_t& outHandlerFn, DiscoveryError& err, lua_State* L) {
	return dynamic::console::discover_console_string_handler(exe, "cores", match_cores, outHandlerFn, err, L, "cores");
}

} // namespace

CommandCores& CommandCores::instance() {
	static CommandCores g_unit;
	return g_unit;
}

void CommandCores::reset() {
	fn_ = 0;
	bound_ = false;
}

void CommandCores::bind(dynamic::BindingReport& report, lua_State* L) {
	dynamic::discovery::discover_single_handler(bound_, fn_, report, L, "console_cores", discover);
}

bool CommandCores::is_bound() const {
	return bound_;
}

void CommandCores::log_bound_sites(lua_State* L) const {
	dynamic::discovery::log_handler_site(L, bound_, fn_, "[ConsoleCores] bound handler=");
}

int CommandCores::invoke(lua_State* L) {
	if (!bound_ || fn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "cores", "handler not_bound; refusing native call");
	}

	std::uint32_t amount = kDefaultCoresAmount;
	if (lua_gettop(L) >= 1) {
		const lua_Integer n = luaL_checkinteger(L, 1);
		if (n < 0 || n > 999) {
			return dynamic::console::lua_entry::push_fail(L, "cores", "amount must be 0..999");
		}
		amount = static_cast<std::uint32_t>(n);
	}

	std::string err;
	void* console = nullptr;
	if (!dynamic::common::game_objects::gameplay_console(L, &console, err)) {
		return dynamic::console::lua_entry::push_fail(L, "cores", err);
	}
	if (!dynamic::guarded_thiscall_1(reinterpret_cast<void*>(fn_), console, amount)) {
		return dynamic::console::lua_entry::push_fail(L, "cores", dynamic::seh_fault_message("cores"));
	}

	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::command_cores