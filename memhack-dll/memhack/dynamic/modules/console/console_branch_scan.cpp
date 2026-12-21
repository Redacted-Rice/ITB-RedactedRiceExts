#include "stdafx.h"
#include "console_branch_scan.h"

namespace dynamic::console {

namespace x86 = dynamic::scan::x86;
namespace body = branch_body;

bool clip_text_span(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span, RvaRange* out) {
	return exe_clip_section_span(exe, ExePeSection::Text, beginRva, span, out);
}

bool text_span_contains_disp32(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint32_t disp) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) { return dynamic::scan::range_contains_disp32(exe, range, disp); });
}

bool text_span_nth_seh_call_target(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::size_t index, std::uint32_t* outTargetRva) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span, [&](const RvaRange& range) {
		return dynamic::scan::nth_seh_call_target_in_range(exe, range, index, outTargetRva);
	});
}

bool text_span_collect_near_calls(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::vector<dynamic::scan::NearCallSite>* sites) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) {
			dynamic::scan::collect_near_call_sites(exe, range, sites);
			return true;
		});
}

bool text_span_find_seh_call_pair_after_u8_test(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) {
			return dynamic::scan::find_seh_call_pair_after_u8_test(exe, range, maxBytesAfterFirstCall, outFirstTarget,
				outSecondTarget);
		});
}

bool text_span_find_near_call_after_push_imm8(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t imm8, std::uint32_t* outTargetRva) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) {
			if (range.span() < x86::kMinRangeSpanPushImm8ThenNearCall) {
				return false;
			}
			return dynamic::scan::find_near_call_target_after_push_imm8(exe, range, imm8, outTargetRva);
		});
}

bool text_span_find_near_call_after_push_reg(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t pushOpcode, bool sehTargetOnly, std::uint32_t* outTargetRva) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) {
			if (range.span() < x86::kMinRangeSpanPushRegThenNearCall) {
				return false;
			}
			return dynamic::scan::find_near_call_target_after_push_reg(exe, range, pushOpcode, sehTargetOnly,
				outTargetRva);
		});
}

bool find_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	if (!bodyRva || !exe_rva_readable(exe, pushRefRva, 1) || base[pushRefRva] != x86::kOpPushImm32) {
		return false;
	}
	RvaRange window{};
	if (!clip_text_span(exe, pushRefRva, body::kScanSpanAfterPushRef, &window)
	    || window.span() < body::kMinClippedWindowSpan) {
		return false;
	}
	for (std::uint32_t rva = pushRefRva + x86::kPushImm32Size;
	     rva + body::kMinBytesAfterPushImm32 < window.end; ++rva) {
		if (base[rva] != x86::kOpAdd || base[rva + 1] != body::kAddModrmEsp
		    || base[rva + 2] != body::kStackFrameCleanupImm24) {
			continue;
		}
		std::uint32_t scan = rva + body::kAddEsp24InsnBytes;
		const std::uint32_t scanEnd = rva + body::kLocalPatternScanForward;
		while (scan + x86::kTestAlEncodingBytes < scanEnd) {
			if (base[scan] == x86::kOpAdd && base[scan + 1] == body::kSubModrmEsp
			    && base[scan + 2] == body::kStackFrameCleanupImm24 && scan + x86::kNearCallSize < window.end
			    && base[scan + 3] == x86::kOpMov && base[scan + 4] == 0xCC) {
				scan += x86::kNearCallSize;
				continue;
			}
			if (base[scan] == x86::kOpTest && base[scan + 1] == x86::kTestModrmAlAl) {
				const std::uint8_t op = base[scan + 2];
				if (op == body::kJccRel8Je || op == body::kJccRel8Jne) {
					*bodyRva = scan + body::kBranchBodyRvaRel8;
					return true;
				}
				if (op == x86::kOpNearJccRel32 && scan + body::kBranchBodyRvaRel32 < window.end) {
					const std::uint8_t op2 = base[scan + 3];
					if (op2 == body::kJccRel32Je || op2 == body::kJccRel32Jne) {
						*bodyRva = scan + body::kBranchBodyRvaRel32;
						return true;
					}
				}
			}
			if (base[scan] == 0x85 && base[scan + 1] == x86::kTestModrmAlAl) {
				const std::uint8_t op = base[scan + 2];
				if (op == body::kJccRel8Je || op == body::kJccRel8Jne) {
					*bodyRva = scan + body::kBranchBodyRvaRel8;
					return true;
				}
				if (op == x86::kOpNearJccRel32 && scan + body::kBranchBodyRvaRel32 < window.end) {
					const std::uint8_t op2 = base[scan + 3];
					if (op2 == body::kJccRel32Je || op2 == body::kJccRel32Jne) {
						*bodyRva = scan + body::kBranchBodyRvaRel32;
						return true;
					}
				}
			}
			++scan;
		}
	}
	return false;
}

} // namespace dynamic::console