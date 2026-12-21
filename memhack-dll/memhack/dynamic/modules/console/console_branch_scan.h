#ifndef DYNAMIC_CONSOLE_CONSOLE_BRANCH_SCAN_H
#define DYNAMIC_CONSOLE_CONSOLE_BRANCH_SCAN_H

#include "../../internal/scan/branch_scan.h"

#include <cstdint>
#include <vector>

namespace dynamic::console {

bool clip_text_span(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span, RvaRange* out);

inline bool find_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva) {
	return dynamic::scan::find_push_imm32_branch_body(exe, pushRefRva, bodyRva);
}

bool text_span_contains_disp32(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span, std::uint32_t disp);

bool text_span_nth_seh_call_target(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::size_t index, std::uint32_t* outTargetRva);

bool text_span_collect_near_calls(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::vector<dynamic::scan::NearCallSite>* sites);

bool text_span_find_seh_call_pair_after_test_al(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget);

bool text_span_find_near_call_after_push_imm8(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t imm8, std::uint32_t* outTargetRva);

bool text_span_find_near_call_after_push_reg(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t pushOpcode, bool sehTargetOnly, std::uint32_t* outTargetRva);

} // namespace dynamic::console

#endif