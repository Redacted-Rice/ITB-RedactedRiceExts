#include "stdafx.h"
#include "branch_scan.h"

#include <cstring>

namespace dynamic::scan {

bool range_contains_disp32(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t disp) {
	if (!range.valid()) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint8_t le[4] = {
		static_cast<std::uint8_t>(disp),
		static_cast<std::uint8_t>(disp >> 8),
		static_cast<std::uint8_t>(disp >> 16),
		static_cast<std::uint8_t>(disp >> 24),
	};
	const std::uint32_t span = range.span();
	for (std::uint32_t i = 0; i + 4 <= span; ++i) {
		if (std::memcmp(base + range.begin + i, le, 4) == 0) {
			return true;
		}
	}
	return false;
}

std::uint32_t range_find_u32_le_rva(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t value) {
	if (!range.valid() || range.span() < 4) {
		return 0;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint8_t le[4] = {
		static_cast<std::uint8_t>(value),
		static_cast<std::uint8_t>(value >> 8),
		static_cast<std::uint8_t>(value >> 16),
		static_cast<std::uint8_t>(value >> 24),
	};
	const std::uint32_t span = range.span();
	for (std::uint32_t i = 0; i + 4 <= span; ++i) {
		if (std::memcmp(base + range.begin + i, le, 4) == 0) {
			return range.begin + i;
		}
	}
	return 0;
}

bool range_contains_lea_disp8(const ExeImageInfo& exe, const RvaRange& range, std::uint8_t disp) {
	if (!range.valid()) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin; rva + 3 < range.end; ++rva) {
		if (base[rva] != 0x8D) {
			continue;
		}
		if (base[rva + 2] == disp) {
			return true;
		}
		if (rva + 6 <= range.end && base[rva + 2] == disp && base[rva + 3] == 0x00 && base[rva + 4] == 0x00 &&
		    base[rva + 5] == 0x00) {
			return true;
		}
	}
	return false;
}

bool near_call_result_captured_in_eax(const ExeImageInfo& exe, std::uint32_t callRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t after = callRva + 5;
	if (!exe_rva_readable(exe, after, 8)) {
		return false;
	}
	if (base[after] == 0x8B && (base[after + 1] == 0xF0 || base[after + 1] == 0xF8 || base[after + 1] == 0xD8
	                            || base[after + 1] == 0xC8)) {
		return true;
	}
	if (base[after] == 0x83 && base[after + 1] == 0xC4 && exe_rva_readable(exe, after + 3, 2)
	    && base[after + 3] == 0x8B
	    && (base[after + 4] == 0xF0 || base[after + 4] == 0xF8 || base[after + 4] == 0xD8
	        || base[after + 4] == 0xC8)) {
		return true;
	}
	return false;
}

bool range_has_field_marker(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t fieldMarkerDisp) {
	if (fieldMarkerDisp == 0) {
		return true;
	}
	return range_contains_disp32(exe, range, fieldMarkerDisp);
}

void collect_near_call_sites(const ExeImageInfo& exe, const RvaRange& range, std::vector<NearCallSite>* sites) {
	if (!sites || !range.valid()) {
		return;
	}
	sites->clear();
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin; rva + 5 <= range.end; ++rva) {
		if (base[rva] != 0xE8) {
			continue;
		}
		const std::uint32_t tgt = exe_decode_near_call_rva(exe, rva);
		if (tgt != 0) {
			sites->push_back({ rva, tgt });
		}
	}
}

bool range_contains_u8_result_test(const ExeImageInfo& exe, const RvaRange& range) {
	if (!range.valid()) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin; rva + 2 <= range.end; ++rva) {
		if (base[rva] == 0x84 && (base[rva + 1] == 0xC0 || base[rva + 1] == 0xC3 || base[rva + 1] == 0xDB)) {
			return true;
		}
	}
	return false;
}

bool nth_seh_call_target_in_range(const ExeImageInfo& exe, const RvaRange& range, std::size_t index,
	std::uint32_t* outTargetRva) {
	if (!outTargetRva || !range.valid() || range.span() < 5) {
		return false;
	}
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, range, &sites);
	std::size_t seen = 0;
	for (const NearCallSite& site : sites) {
		if (!exe_match_seh_routine(exe, site.targetRva)) {
			continue;
		}
		if (seen == index) {
			*outTargetRva = site.targetRva;
			return true;
		}
		++seen;
	}
	return false;
}

bool find_seh_call_pair_after_u8_test(const ExeImageInfo& exe, const RvaRange& range,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget) {
	if (!outFirstTarget || !outSecondTarget || !range.valid() || range.span() < 5) {
		return false;
	}
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, range, &sites);
	for (const NearCallSite& first : sites) {
		if (!exe_match_seh_routine(exe, first.targetRva)) {
			continue;
		}
		const std::uint32_t limit = first.siteRva + maxBytesAfterFirstCall;
		for (const NearCallSite& second : sites) {
			if (second.siteRva <= first.siteRva) {
				continue;
			}
			if (second.siteRva > limit) {
				break;
			}
			if (!exe_match_seh_routine(exe, second.targetRva) || second.targetRva == first.targetRva) {
				continue;
			}
			const RvaRange between = { first.siteRva + 5u, second.siteRva };
			if (!range_contains_u8_result_test(exe, between)) {
				continue;
			}
			*outFirstTarget = first.targetRva;
			*outSecondTarget = second.targetRva;
			return true;
		}
	}
	return false;
}

bool find_near_call_target_after_push_imm8(const ExeImageInfo& exe, const RvaRange& range, std::uint8_t imm8,
	std::uint32_t* outTargetRva) {
	if (!outTargetRva || !range.valid() || range.span() < 7) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin; rva + 7 <= range.end; ++rva) {
		if (base[rva] != 0x6A || base[rva + 1] != imm8) {
			continue;
		}
		for (std::uint32_t scan = rva + 2; scan + 5 <= range.end; ++scan) {
			if (base[scan] != 0xE8) {
				continue;
			}
			const std::uint32_t tgt = exe_decode_near_call_rva(exe, scan);
			if (tgt == 0) {
				continue;
			}
			*outTargetRva = tgt;
			return true;
		}
	}
	return false;
}

bool find_near_call_target_after_push_reg(const ExeImageInfo& exe, const RvaRange& range, std::uint8_t pushOpcode,
	bool sehTargetOnly, std::uint32_t* outTargetRva) {
	if (!outTargetRva || !range.valid() || range.span() < 6) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin + 1; rva + 5 <= range.end; ++rva) {
		if (base[rva - 1] != pushOpcode || base[rva] != 0xE8) {
			continue;
		}
		const std::uint32_t tgt = exe_decode_near_call_rva(exe, rva);
		if (tgt == 0) {
			continue;
		}
		if (sehTargetOnly && !exe_match_seh_routine(exe, tgt)) {
			continue;
		}
		*outTargetRva = tgt;
		return true;
	}
	return false;
}

bool collect_seh_callees_in_range(const ExeImageInfo& exe, const RvaRange& range,
	std::vector<std::uint32_t>* targets) {
	if (!targets || !range.valid() || range.span() < 5) {
		return false;
	}
	targets->clear();
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, range, &sites);
	for (const NearCallSite& site : sites) {
		if (exe_match_seh_routine(exe, site.targetRva)) {
			targets->push_back(site.targetRva);
		}
	}
	return !targets->empty();
}

bool collect_near_callees_in_range(const ExeImageInfo& exe, const RvaRange& range,
	std::vector<std::uint32_t>* targets) {
	if (!targets || !range.valid() || range.span() < 5) {
		return false;
	}
	targets->clear();
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, range, &sites);
	for (const NearCallSite& site : sites) {
		targets->push_back(site.targetRva);
	}
	return !targets->empty();
}

std::uint32_t next_near_call_site(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t endRva) {
	if (endRva <= beginRva) {
		return 0;
	}
	const RvaRange range = { beginRva, endRva };
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin; rva + 5 <= range.end; ++rva) {
		if (base[rva] == 0xE8) {
			return rva;
		}
	}
	return 0;
}

} // namespace dynamic::scan