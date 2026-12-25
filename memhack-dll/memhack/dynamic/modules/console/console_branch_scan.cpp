#include "stdafx.h"
#include "console_branch_scan.h"

namespace dynamic::console {

namespace x86 = dynamic::scan::x86;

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

bool text_span_find_seh_call_pair_after_test_al(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget) {
	return dynamic::scan::with_clipped_section_span(exe, ExePeSection::Text, beginRva, span,
		[&](const RvaRange& range) {
			return dynamic::scan::find_seh_call_pair_after_test_al(exe, range, maxBytesAfterFirstCall, outFirstTarget,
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

} // namespace dynamic::console
