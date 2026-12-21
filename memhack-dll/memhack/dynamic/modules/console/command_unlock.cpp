#include "stdafx.h"
#include "command_unlock.h"
#include "matchers.h"
#include "../../internal/discovery/single_handler.h"
#include "console_branch_scan.h"
#include "lua_entry.h"
#include "../../internal/invoke/guarded_invoke.h"
#include "../get_profile/resolve.h"
#include "../../internal/scan/branch_scan.h"
#include "../../internal/scan/exe_scan.h"
#include "../../../log.h"

#include <sstream>

namespace dynamic::console::command_unlock {

namespace {

namespace x86 = dynamic::scan::x86;

constexpr std::uint32_t kBranchActionScanSpan = 0x100u;
constexpr std::uint32_t kNearCallSiteMinRemainingBytes = 12u;
constexpr std::uint32_t kPostCallPatternScanEnd = 24u;
constexpr std::uint32_t kAddEspImm8InsnBytes = 3u;
constexpr std::uint8_t kMovEaxToEcx = 0xC8;

bool match_profile_action(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<dynamic::console::HandlerMatch*>(result);

	std::uint32_t branch = 0;
	if (!find_branch_body(exe, refRva, &branch)) {
		return false;
	}

	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	RvaRange branchWindow{};
	if (!clip_text_span(exe, branch, kBranchActionScanSpan, &branchWindow)) {
		return false;
	}

	std::uint32_t getterRva = 0;
	auto& profileGetter = dynamic::get_profile::GetProfile::instance();
	if (profileGetter.is_bound() && profileGetter.fn() != 0) {
		getterRva = exe_va_to_rva(exe, profileGetter.fn());
	}

	for (std::uint32_t rva = branchWindow.begin; rva + kNearCallSiteMinRemainingBytes <= branchWindow.end; ++rva) {
		if (base[rva] != x86::kOpNearCall) {
			continue;
		}
		const std::uint32_t tgt = exe_decode_near_call_rva(exe, rva);
		if (!exe_match_seh_routine(exe, tgt)) {
			continue;
		}
		if (getterRva != 0 && tgt != getterRva) {
			continue;
		}

		std::uint32_t scan = rva + x86::kBytesAfterNearCallSite;
		const std::uint32_t scanEnd = rva + kPostCallPatternScanEnd;
		if (scan + kAddEspImm8InsnBytes < scanEnd && base[scan] == x86::kOpAdd && base[scan + 1] == 0xC4) {
			scan += kAddEspImm8InsnBytes;
		}
		if (scan + x86::kTestAlEncodingBytes >= scanEnd || base[scan] != x86::kOpMov || base[scan + 1] != kMovEaxToEcx) {
			continue;
		}
		const std::uint32_t actionCall = dynamic::scan::next_near_call_site(exe, scan + 2, scanEnd);
		if (!actionCall) {
			continue;
		}
		const std::uint32_t action = exe_decode_near_call_rva(exe, actionCall);
		if (!exe_match_seh_routine(exe, action) || action == tgt) {
			continue;
		}
		out->handlerRva = action;
		return true;
	}
	return false;
}

bool discover_one(const ExeImageInfo& exe, const char* needle, std::uintptr_t& outFn, DiscoveryError& err,
	lua_State* L, const char* logName) {
	return dynamic::console::discover_console_string_handler(exe, needle, match_profile_action, outFn, err, L, logName);
}

} // namespace

CommandUnlock& CommandUnlock::instance() {
	static CommandUnlock g_unit;
	return g_unit;
}

void CommandUnlock::reset() {
	unlockAllFn_ = 0;
	unlockAchFn_ = 0;
	bound_ = false;
}

void CommandUnlock::bind(dynamic::BindingReport& report, lua_State* L) {
	if (bound_) {
		return;
	}
	ExeImageInfo image{};
	if (!get_exe_image_info(image)) {
		report.add_failure("console_unlock", DiscoveryStage::Exe, "no_process");
		return;
	}

	DiscoveryError errAll{};
	DiscoveryError errAch{};
	const bool okAll = discover_one(image, "unlock all", unlockAllFn_, errAll, L, "unlockAll");
	const bool okAch = discover_one(image, "unlock ach", unlockAchFn_, errAch, L, "unlockAllAchievements");
	if (!okAll) {
		report.add_failure("console_unlockAll", errAll.stage, errAll.code, errAll.detail);
	}
	if (!okAch) {
		report.add_failure("console_unlockAllAchievements", errAch.stage, errAch.code, errAch.detail);
	}
	if (!okAll && !okAch) {
		return;
	}
	bound_ = true;
}

bool CommandUnlock::is_bound() const {
	return bound_;
}

void CommandUnlock::log_bound_sites(lua_State* L) const {
	if (!L || !bound_) {
		return;
	}
	log(L, std::string("[ConsoleUnlock] bound unlockAll=") + std::to_string(unlockAllFn_)
		+ " unlockAch=" + std::to_string(unlockAchFn_));
}

int CommandUnlock::invoke_all(lua_State* L) {
	if (!bound_ || unlockAllFn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "unlockAll", "handler not_bound; refusing native call");
	}
	return dynamic::console::lua_entry::invoke_profile_thiscall_0(L, unlockAllFn_, "unlockAll");
}

int CommandUnlock::invoke_all_achievements(lua_State* L) {
	if (!bound_ || unlockAchFn_ == 0) {
		return dynamic::console::lua_entry::push_fail(L, "unlockAllAchievements", "handler not_bound; refusing native call");
	}
	return dynamic::console::lua_entry::invoke_profile_thiscall_0(L, unlockAchFn_, "unlockAllAchievements");
}

} // namespace dynamic::console::command_unlock
