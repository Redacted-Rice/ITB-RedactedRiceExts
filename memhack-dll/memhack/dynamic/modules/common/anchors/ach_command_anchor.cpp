#include "stdafx.h"
#include "ach_command_anchor.h"
#include "../../../internal/scan/branch_scan.h"
#include "../../../internal/scan/exe_scan.h"
#include "../../../internal/scan/xref_walk.h"
#include "../../../../process.h"
#include "../../../../log.h"

#include <string>

namespace dynamic::common::ach_command_anchor {

namespace {

constexpr const char* kAchNeedle = "ach";
constexpr std::uint32_t kAchBranchSpan = 0x200u;

Anchor g_anchor{};
DiscoveryError g_lastErr{};

bool scan_has_lea_disp70(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t limit) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = begin; rva + 3 < limit; ++rva) {
		if (base[rva] != 0x8D) {
			continue;
		}
		if (base[rva + 2] == 0x70) {
			return true;
		}
		if (rva + 6 <= limit && base[rva + 2] == 0x70 && base[rva + 3] == 0x00 && base[rva + 4] == 0x00 &&
		    base[rva + 5] == 0x00) {
			return true;
		}
	}
	return false;
}

bool call_result_captured_in_reg(const ExeImageInfo& exe, std::uint32_t callRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t after = callRva + 5;
	if (!exe_rva_readable(exe, after, 8)) {
		return false;
	}
	// mov esi/edi/ebx/ecx, eax
	if (base[after] == 0x8B && (base[after + 1] == 0xF0 || base[after + 1] == 0xF8 || base[after + 1] == 0xD8
	                            || base[after + 1] == 0xC8)) {
		return true;
	}
	// add esp, imm8 ; mov e**, eax
	if (base[after] == 0x83 && base[after + 1] == 0xC4 && exe_rva_readable(exe, after + 3, 2)
	    && base[after + 3] == 0x8B
	    && (base[after + 4] == 0xF0 || base[after + 4] == 0xF8 || base[after + 4] == 0xD8
	        || base[after + 4] == 0xC8)) {
		return true;
	}
	return false;
}

// Finds add/sync handlers and the profile getter in the ach branch body.
bool fill_anchor_from_branch(const ExeImageInfo& exe, std::uint32_t branchRva, Anchor& out) {
	out = {};
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	std::uint32_t scanBegin = branchRva;
	std::uint32_t scanEnd = branchRva + kAchBranchSpan;
	if (!exe_clip_rva_range(exe, ".text", branchRva, scanEnd, &scanBegin, &scanEnd)) {
		return false;
	}
	const std::uint32_t limit = scanEnd;

	for (std::uint32_t rva = scanBegin; rva + 20 < limit; ++rva) {
		if (base[rva] != 0x6A || base[rva + 1] != 0x01) {
			continue;
		}
		if (!scan_has_lea_disp70(exe, rva + 2, rva + 18)) {
			continue;
		}
		const std::uint32_t call1 = dynamic::scan::next_near_call_site(exe, rva + 2, rva + 24);
		if (!call1) {
			continue;
		}
		const std::uint32_t addRva = exe_decode_near_call_rva(exe, call1);
		if (!exe_match_seh_routine(exe, addRva)) {
			continue;
		}
		const std::uint32_t call2 = dynamic::scan::next_near_call_site(exe, call1 + 5, call1 + 40);
		if (!call2) {
			continue;
		}
		const std::uint32_t syncRva = exe_decode_near_call_rva(exe, call2);
		if (!exe_match_seh_routine(exe, syncRva)) {
			continue;
		}

		const std::uint32_t pushOneSiteRva = rva;
		const std::uint32_t scanMin =
			(pushOneSiteRva > branchRva + 0xA0) ? (pushOneSiteRva - 0xA0) : branchRva;
		std::uint32_t profileRva = 0;
		for (std::uint32_t at = pushOneSiteRva; at > scanMin; --at) {
			if (base[at] != 0xE8) {
				if (at == scanMin) {
					break;
				}
				continue;
			}
			const std::uint32_t tgt = exe_decode_near_call_rva(exe, at);
			if (!exe_match_seh_routine(exe, tgt) || tgt == addRva || tgt == syncRva
			    || !call_result_captured_in_reg(exe, at)) {
				if (at == scanMin) {
					break;
				}
				continue;
			}
			profileRva = tgt;
			break;
		}
		if (profileRva == 0) {
			continue;
		}

		out.addFn = exe_rva_to_va(exe, addRva);
		out.syncFn = exe_rva_to_va(exe, syncRva);
		out.profileGetterFn = exe_rva_to_va(exe, profileRva);
		return true;
	}
	return false;
}

bool match_ach_command_ref(const dynamic::xref_walk::WalkContext& ctx, std::uint32_t /*strRva*/, std::uint32_t refRva,
	void* result) {
	const ExeImageInfo& exe = *ctx.exe;
	auto* out = static_cast<Anchor*>(result);

	std::uint32_t branch = 0;
	if (!dynamic::scan::find_console_branch_body(exe, refRva, &branch)) {
		return false;
	}
	if (!scan_has_lea_disp70(exe, branch, branch + kAchBranchSpan)) {
		return false;
	}
	return fill_anchor_from_branch(exe, branch, *out);
}

Anchor discover_into(DiscoveryError& err) {
	Anchor found{};

	ExeImageInfo exe{};
	if (!get_exe_image_info(exe)) {
		discovery_error_set(err, DiscoveryStage::Exe, "no_process");
		return found;
	}

	if (!dynamic::xref_walk::walk_string_command(exe, kAchNeedle, match_ach_command_ref, &found, err)) {
		return found;
	}

	found.ok = true;
	return found;
}

} // namespace

AchCommandAnchor& AchCommandAnchor::instance() {
	static AchCommandAnchor g_unit;
	return g_unit;
}

void AchCommandAnchor::reset() {
	g_anchor = {};
	g_lastErr = {};
}

bool AchCommandAnchor::is_bound() const {
	return g_anchor.ok;
}

Anchor AchCommandAnchor::get_anchor() {
	if (g_anchor.ok) {
		return g_anchor;
	}

	DiscoveryError err{};
	const Anchor found = discover_into(err);
	if (!found.ok) {
		g_lastErr = err;
		return found;
	}

	g_anchor = found;
	g_lastErr = {};
	return g_anchor;
}

void AchCommandAnchor::bind(dynamic::BindingReport& report, lua_State* /*L*/) {
	if (is_bound()) {
		return;
	}
	const Anchor anchor = this->get_anchor();
	if (!anchor.ok) {
		report.add_failure("ach_command_anchor", g_lastErr.stage, g_lastErr.code, g_lastErr.detail);
	}
}

void AchCommandAnchor::log_bound_sites(lua_State* L) const {
	if (!L || !g_anchor.ok) {
		return;
	}
	const std::string msg = std::string("[AchCommandAnchor] bound add=") + std::to_string(g_anchor.addFn)
		+ " sync=" + std::to_string(g_anchor.syncFn)
		+ " profileGetter=" + std::to_string(g_anchor.profileGetterFn);
	log(L, msg);
}

} // namespace dynamic::common::ach_command_anchor
