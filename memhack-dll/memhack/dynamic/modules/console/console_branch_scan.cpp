#include "stdafx.h"
#include "console_branch_scan.h"

namespace dynamic::console {

namespace {

constexpr std::uint32_t kBranchBodyScanSpan = 0x55u;

} // namespace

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
			if (range.span() < 7) {
				return false;
			}
			return dynamic::scan::find_near_call_target_after_push_imm8(exe, range, imm8, outTargetRva);
		});
}

bool text_span_find_near_call_after_push_reg(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t pushOpcode, bool sehTargetOnly, std::uint32_t* outTargetRva) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) {
			if (range.span() < 6) {
				return false;
			}
			return dynamic::scan::find_near_call_target_after_push_reg(exe, range, pushOpcode, sehTargetOnly,
				outTargetRva);
		});
}

bool find_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	if (!bodyRva || !exe_rva_readable(exe, pushRefRva, 1) || base[pushRefRva] != 0x68) {
		return false;
	}
	RvaRange window{};
	if (!clip_text_span(exe, pushRefRva, kBranchBodyScanSpan, &window) || window.span() < 12) {
		return false;
	}
	for (std::uint32_t rva = pushRefRva + 5; rva + 12 < window.end; ++rva) {
		if (base[rva] != 0x83 || base[rva + 1] != 0xC4 || base[rva + 2] != 0x18) {
			continue;
		}
		std::uint32_t scan = rva + 3;
		const std::uint32_t scanEnd = rva + 18;
		while (scan + 2 < scanEnd) {
			if (base[scan] == 0x83 && base[scan + 1] == 0xEC && base[scan + 2] == 0x18 && scan + 5 < window.end &&
			    base[scan + 3] == 0x8B && base[scan + 4] == 0xCC) {
				scan += 5;
				continue;
			}
			if (base[scan] == 0x84 && base[scan + 1] == 0xC0) {
				const std::uint8_t op = base[scan + 2];
				if (op == 0x74 || op == 0x75) {
					*bodyRva = scan + 4;
					return true;
				}
				if (op == 0x0F && scan + 8 < window.end) {
					const std::uint8_t op2 = base[scan + 3];
					if (op2 == 0x84 || op2 == 0x85) {
						*bodyRva = scan + 8;
						return true;
					}
				}
			}
			if (base[scan] == 0x85 && base[scan + 1] == 0xC0) {
				const std::uint8_t op = base[scan + 2];
				if (op == 0x74 || op == 0x75) {
					*bodyRva = scan + 4;
					return true;
				}
				if (op == 0x0F && scan + 8 < window.end) {
					const std::uint8_t op2 = base[scan + 3];
					if (op2 == 0x84 || op2 == 0x85) {
						*bodyRva = scan + 8;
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