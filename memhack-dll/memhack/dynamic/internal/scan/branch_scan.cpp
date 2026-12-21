#include "stdafx.h"
#include "branch_scan.h"

#include <cstring>

namespace dynamic::scan {

bool range_contains_disp32(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t disp) {
	if (!range.valid()) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint8_t le[x86::kImm32Size] = {
		static_cast<std::uint8_t>(disp),
		static_cast<std::uint8_t>(disp >> 8),
		static_cast<std::uint8_t>(disp >> 16),
		static_cast<std::uint8_t>(disp >> 24),
	};
	const std::uint32_t span = range.span();
	for (std::uint32_t i = 0; i + x86::kImm32Size <= span; ++i) {
		if (std::memcmp(base + range.begin + i, le, x86::kImm32Size) == 0) {
			return true;
		}
	}
	return false;
}

std::uint32_t range_find_u32_le_rva(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t value) {
	if (!range.valid() || range.span() < x86::kMinRangeSpanImm32) {
		return 0;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint8_t le[x86::kImm32Size] = {
		static_cast<std::uint8_t>(value),
		static_cast<std::uint8_t>(value >> 8),
		static_cast<std::uint8_t>(value >> 16),
		static_cast<std::uint8_t>(value >> 24),
	};
	const std::uint32_t span = range.span();
	for (std::uint32_t i = 0; i + x86::kImm32Size <= span; ++i) {
		if (std::memcmp(base + range.begin + i, le, x86::kImm32Size) == 0) {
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
	for (std::uint32_t rva = range.begin; rva + x86::kLeaModrmMinBytes < range.end; ++rva) {
		if (base[rva] != x86::kOpLea) {
			continue;
		}
		if (base[rva + 2] == disp) {
			return true;
		}
		if (rva + x86::kLeaDisp32EncodingBytes <= range.end && base[rva + 2] == disp && base[rva + 3] == 0x00 &&
		    base[rva + 4] == 0x00 && base[rva + 5] == 0x00) {
			return true;
		}
	}
	return false;
}

bool near_call_result_captured_in_eax(const ExeImageInfo& exe, std::uint32_t callRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t after = callRva + x86::kBytesAfterNearCallSite;
	if (!exe_rva_readable(exe, after, x86::kReadableBytesAfterNearCall)) {
		return false;
	}
	if (base[after] == x86::kOpMov && (base[after + 1] == x86::kMovEaxToEsi || base[after + 1] == x86::kMovEaxToEdi
	                                   || base[after + 1] == x86::kMovEaxToEbx
	                                   || base[after + 1] == x86::kMovEaxToEcx)) {
		return true;
	}
	if (base[after] == x86::kOpAdd && base[after + 1] == 0xC4 && exe_rva_readable(exe, after + 3, 2)
	    && base[after + 3] == x86::kOpMov
	    && (base[after + 4] == x86::kMovEaxToEsi || base[after + 4] == x86::kMovEaxToEdi
	        || base[after + 4] == x86::kMovEaxToEbx || base[after + 4] == x86::kMovEaxToEcx)) {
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
	for (std::uint32_t rva = range.begin; rva + x86::kNearCallSize <= range.end; ++rva) {
		if (base[rva] != x86::kOpNearCall) {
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
	for (std::uint32_t rva = range.begin; rva + x86::kTestAlEncodingBytes <= range.end; ++rva) {
		if (base[rva] == x86::kOpTest && (base[rva + 1] == x86::kTestModrmAlAl || base[rva + 1] == x86::kTestModrmAlBl
		                                  || base[rva + 1] == x86::kTestModrmAlDb)) {
			return true;
		}
	}
	return false;
}

bool nth_seh_call_target_in_range(const ExeImageInfo& exe, const RvaRange& range, std::size_t index,
	std::uint32_t* outTargetRva) {
	if (!outTargetRva || !range.valid() || range.span() < x86::kMinRangeSpanNearCall) {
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

bool find_seh_call_pair_after_test_al(const ExeImageInfo& exe, const RvaRange& range,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget) {
	if (!outFirstTarget || !outSecondTarget || !range.valid() || range.span() < x86::kMinRangeSpanNearCall) {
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
			const RvaRange between = { first.siteRva + x86::kBytesAfterNearCallSite, second.siteRva };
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
	if (!outTargetRva || !range.valid() || range.span() < x86::kMinRangeSpanPushImm8ThenNearCall) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin; rva + x86::kMinRangeSpanPushImm8ThenNearCall <= range.end; ++rva) {
		if (base[rva] != x86::kOpPushImm8 || base[rva + 1] != imm8) {
			continue;
		}
		for (std::uint32_t scan = rva + x86::kPushImm8Size; scan + x86::kNearCallSize <= range.end; ++scan) {
			if (base[scan] != x86::kOpNearCall) {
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
	if (!outTargetRva || !range.valid() || range.span() < x86::kMinRangeSpanPushRegThenNearCall) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = range.begin + 1; rva + x86::kNearCallSize <= range.end; ++rva) {
		if (base[rva - 1] != pushOpcode || base[rva] != x86::kOpNearCall) {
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
	if (!targets || !range.valid() || range.span() < x86::kMinRangeSpanNearCall) {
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
	if (!targets || !range.valid() || range.span() < x86::kMinRangeSpanNearCall) {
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
	for (std::uint32_t rva = range.begin; rva + x86::kNearCallSize <= range.end; ++rva) {
		if (base[rva] == x86::kOpNearCall) {
			return rva;
		}
	}
	return 0;
}

bool find_push_imm32_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	if (!bodyRva || !exe_rva_readable(exe, pushRefRva, 1) || base[pushRefRva] != x86::kOpPushImm32) {
		return false;
	}
	RvaRange window{};
	if (!exe_clip_section_span(exe, ExePeSection::Text, pushRefRva, push_imm32_branch_body::kScanSpanAfterPushRef,
	        &window)
	    || window.span() < push_imm32_branch_body::kMinClippedWindowSpan) {
		return false;
	}
	for (std::uint32_t rva = pushRefRva + x86::kPushImm32Size;
	     rva + push_imm32_branch_body::kMinBytesAfterPushImm32 < window.end; ++rva) {
		if (base[rva] != x86::kOpAdd || base[rva + 1] != push_imm32_branch_body::kAddModrmEsp
		    || base[rva + 2] != push_imm32_branch_body::kStackFrameCleanupImm24) {
			continue;
		}
		std::uint32_t scan = rva + push_imm32_branch_body::kAddEsp24InsnBytes;
		const std::uint32_t scanEnd = rva + push_imm32_branch_body::kLocalPatternScanForward;
		while (scan + x86::kTestAlEncodingBytes < scanEnd) {
			if (base[scan] == x86::kOpAdd && base[scan + 1] == push_imm32_branch_body::kSubModrmEsp
			    && base[scan + 2] == push_imm32_branch_body::kStackFrameCleanupImm24
			    && scan + x86::kNearCallSize < window.end
			    && base[scan + 3] == x86::kOpMov && base[scan + 4] == x86::kModrmMovEaxToCl) {
				scan += x86::kNearCallSize;
				continue;
			}
			if (base[scan] == x86::kOpTest && base[scan + 1] == x86::kTestModrmAlAl) {
				const std::uint8_t op = base[scan + 2];
				if (op == push_imm32_branch_body::kJccRel8Je || op == push_imm32_branch_body::kJccRel8Jne) {
					*bodyRva = scan + push_imm32_branch_body::kBranchBodyRvaRel8;
					return true;
				}
				if (op == x86::kOpNearJccRel32 && scan + push_imm32_branch_body::kBranchBodyRvaRel32 < window.end) {
					const std::uint8_t op2 = base[scan + 3];
					if (op2 == push_imm32_branch_body::kJccRel32Je
					    || op2 == push_imm32_branch_body::kJccRel32Jne) {
						*bodyRva = scan + push_imm32_branch_body::kBranchBodyRvaRel32;
						return true;
					}
				}
			}
			if (base[scan] == x86::kOpTestGpr32 && base[scan + 1] == x86::kTestModrmAlAl) {
				const std::uint8_t op = base[scan + 2];
				if (op == push_imm32_branch_body::kJccRel8Je || op == push_imm32_branch_body::kJccRel8Jne) {
					*bodyRva = scan + push_imm32_branch_body::kBranchBodyRvaRel8;
					return true;
				}
				if (op == x86::kOpNearJccRel32 && scan + push_imm32_branch_body::kBranchBodyRvaRel32 < window.end) {
					const std::uint8_t op2 = base[scan + 3];
					if (op2 == push_imm32_branch_body::kJccRel32Je
					    || op2 == push_imm32_branch_body::kJccRel32Jne) {
						*bodyRva = scan + push_imm32_branch_body::kBranchBodyRvaRel32;
						return true;
					}
				}
			}
			++scan;
		}
	}
	return false;
}

} // namespace dynamic::scan