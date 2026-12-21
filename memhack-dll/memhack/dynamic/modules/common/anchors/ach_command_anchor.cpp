#include "stdafx.h"
#include "ach_command_anchor.h"
#include "../../console/console_branch_scan.h"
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
constexpr std::uint8_t kAchLeaDisp = 0x70u;
constexpr std::uint8_t kPushOneImm8 = 0x01u;
constexpr std::uint32_t kPushOneSiteMinRemaining = 20u;
constexpr std::uint32_t kLeaMarkerWindowBytes = 16u;
constexpr std::uint32_t kFirstNearCallSearchEnd = 24u;
constexpr std::uint32_t kSecondNearCallSearchEnd = 40u;
constexpr std::uint32_t kProfileGetterBackwardSpan = 0xA0u;

namespace x86 = dynamic::scan::x86;

Anchor g_anchor{};
DiscoveryError g_lastErr{};

// Finds add/sync handlers and the profile getter in the ach branch body.
bool fill_anchor_from_branch(const ExeImageInfo& exe, const RvaRange& branchWindow, Anchor& out) {
	out = {};
	if (!branchWindow.valid()) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t branchRva = branchWindow.begin;

	for (std::uint32_t rva = branchWindow.begin; rva + kPushOneSiteMinRemaining < branchWindow.end; ++rva) {
		if (base[rva] != x86::kOpPushImm8 || base[rva + 1] != kPushOneImm8) {
			continue;
		}
		const RvaRange leaWindow = { rva + x86::kPushImm8Size, rva + x86::kPushImm8Size + kLeaMarkerWindowBytes };
		if (!dynamic::scan::range_contains_lea_disp8(exe, leaWindow, kAchLeaDisp)) {
			continue;
		}
		const std::uint32_t call1 =
			dynamic::scan::next_near_call_site(exe, rva + x86::kPushImm8Size, rva + kFirstNearCallSearchEnd);
		if (!call1) {
			continue;
		}
		const std::uint32_t addRva = exe_decode_near_call_rva(exe, call1);
		if (!exe_match_seh_routine(exe, addRva)) {
			continue;
		}
		const std::uint32_t call2 = dynamic::scan::next_near_call_site(exe, call1 + x86::kBytesAfterNearCallSite,
			call1 + kSecondNearCallSearchEnd);
		if (!call2) {
			continue;
		}
		const std::uint32_t syncRva = exe_decode_near_call_rva(exe, call2);
		if (!exe_match_seh_routine(exe, syncRva)) {
			continue;
		}

		const std::uint32_t pushOneSiteRva = rva;
		const std::uint32_t scanMin = (pushOneSiteRva > branchRva + kProfileGetterBackwardSpan)
			? (pushOneSiteRva - kProfileGetterBackwardSpan)
			: branchRva;
		std::uint32_t profileRva = 0;
		for (std::uint32_t at = pushOneSiteRva; at > scanMin; --at) {
			if (base[at] != x86::kOpNearCall) {
				if (at == scanMin) {
					break;
				}
				continue;
			}
			const std::uint32_t tgt = exe_decode_near_call_rva(exe, at);
			if (!exe_match_seh_routine(exe, tgt) || tgt == addRva || tgt == syncRva
			    || !dynamic::scan::near_call_result_captured_in_eax(exe, at)) {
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
	if (!dynamic::console::find_branch_body(exe, refRva, &branch)) {
		return false;
	}
	RvaRange branchWindow{};
	if (!exe_clip_section_span(exe, ExePeSection::Text, branch, kAchBranchSpan, &branchWindow)) {
		return false;
	}
	if (!dynamic::scan::range_contains_lea_disp8(exe, branchWindow, kAchLeaDisp)) {
		return false;
	}
	return fill_anchor_from_branch(exe, branchWindow, *out);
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