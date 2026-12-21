#ifndef DYNAMIC_CONSOLE_CONSOLE_BRANCH_SCAN_H
#define DYNAMIC_CONSOLE_CONSOLE_BRANCH_SCAN_H

#include "../../internal/scan/branch_scan.h"

#include <cstdint>
#include <vector>

namespace dynamic::console {

namespace branch_body {

constexpr std::uint32_t kScanSpanAfterPushRef = 0x55u;
constexpr std::uint32_t kMinClippedWindowSpan = 12u;
constexpr std::uint32_t kMinBytesAfterPushImm32 = 12u;
constexpr std::uint32_t kAddEsp24InsnBytes = 3u;
constexpr std::uint32_t kLocalPatternScanForward = 18u;

constexpr std::uint8_t kAddModrmEsp = 0xC4;
constexpr std::uint8_t kSubModrmEsp = 0xEC;
constexpr std::uint8_t kStackFrameCleanupImm24 = 0x18;

constexpr std::uint32_t kBranchBodyRvaRel8 = 4u;
constexpr std::uint32_t kBranchBodyRvaRel32 = 8u;
constexpr std::uint8_t kJccRel8Je = 0x74;
constexpr std::uint8_t kJccRel8Jne = 0x75;
constexpr std::uint8_t kJccRel32Je = 0x84;
constexpr std::uint8_t kJccRel32Jne = 0x85;

} // namespace branch_body

bool clip_text_span(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span, RvaRange* out);

// Dev console string ref (push imm32) through add esp,18 / test / jcc to handler body
bool find_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva);

bool text_span_contains_disp32(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span, std::uint32_t disp);

bool text_span_nth_seh_call_target(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::size_t index, std::uint32_t* outTargetRva);

bool text_span_collect_near_calls(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::vector<dynamic::scan::NearCallSite>* sites);

bool text_span_find_seh_call_pair_after_u8_test(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget);

bool text_span_find_near_call_after_push_imm8(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t imm8, std::uint32_t* outTargetRva);

bool text_span_find_near_call_after_push_reg(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint8_t pushOpcode, bool sehTargetOnly, std::uint32_t* outTargetRva);

} // namespace dynamic::console

#endif