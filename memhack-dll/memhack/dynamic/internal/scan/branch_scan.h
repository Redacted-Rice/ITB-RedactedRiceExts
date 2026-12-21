#ifndef DYNAMIC_SCAN_BRANCH_SCAN_H
#define DYNAMIC_SCAN_BRANCH_SCAN_H

#include "exe_scan.h"
#include "x86_instructions.h"

#include <cstdint>
#include <vector>

namespace dynamic::scan {

// Pattern after dev console push imm32 string ref - add esp,18 / test / jcc to handler body
namespace push_imm32_branch_body {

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

} // namespace push_imm32_branch_body

struct NearCallSite {
	std::uint32_t siteRva = 0;
	std::uint32_t targetRva = 0;
};

// [range.begin, range.end) should be clipped by caller as appropriate

// Clip [beginRva, beginRva + span) into section
template<typename Fn>
bool with_clipped_section_span(const ExeImageInfo& exe, ExePeSection section, std::uint32_t beginRva,
	std::uint32_t span, Fn&& fn);

bool range_contains_disp32(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t disp);

// First match rva of little endian u32 in range or 0
std::uint32_t range_find_u32_le_rva(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t value);

bool range_contains_lea_disp8(const ExeImageInfo& exe, const RvaRange& range, std::uint8_t disp);

// After `call` at callRva, is the return value stored from eax into another reg?
bool near_call_result_captured_in_eax(const ExeImageInfo& exe, std::uint32_t callRva);

void collect_near_call_sites(const ExeImageInfo& exe, const RvaRange& range, std::vector<NearCallSite>* sites);

bool range_contains_u8_result_test(const ExeImageInfo& exe, const RvaRange& range);

bool nth_seh_call_target_in_range(const ExeImageInfo& exe, const RvaRange& range, std::size_t index,
	std::uint32_t* outTargetRva);

bool find_seh_call_pair_after_test_al(const ExeImageInfo& exe, const RvaRange& range,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget);

bool find_push_imm32_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva);

bool find_near_call_target_after_push_imm8(const ExeImageInfo& exe, const RvaRange& range, std::uint8_t imm8,
	std::uint32_t* outTargetRva);

bool find_near_call_target_after_push_reg(const ExeImageInfo& exe, const RvaRange& range, std::uint8_t pushOpcode,
	bool sehTargetOnly, std::uint32_t* outTargetRva);

std::uint32_t next_near_call_site(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t endRva);

bool range_has_field_marker(const ExeImageInfo& exe, const RvaRange& range, std::uint32_t fieldMarkerDisp);

bool collect_seh_callees_in_range(const ExeImageInfo& exe, const RvaRange& range,
	std::vector<std::uint32_t>* targets);

bool collect_near_callees_in_range(const ExeImageInfo& exe, const RvaRange& range,
	std::vector<std::uint32_t>* targets);

} // namespace dynamic::scan

template<typename Fn>
bool dynamic::scan::with_clipped_section_span(const ExeImageInfo& exe, ExePeSection section, std::uint32_t beginRva,
	std::uint32_t span, Fn&& fn) {
	RvaRange range{};
	if (!exe_clip_section_span(exe, section, beginRva, span, &range)) {
		return false;
	}
	return fn(range);
}

#endif