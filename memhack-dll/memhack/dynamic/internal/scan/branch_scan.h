#ifndef DYNAMIC_SCAN_BRANCH_SCAN_H
#define DYNAMIC_SCAN_BRANCH_SCAN_H

#include "../../../process.h"

#include <cstdint>
#include <vector>

namespace dynamic::scan {

struct NearCallSite {
	std::uint32_t siteRva = 0;
	std::uint32_t targetRva = 0;
};

bool branch_contains_disp32(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span, std::uint32_t disp);

inline bool function_contains_disp32(const ExeImageInfo& exe, std::uint32_t fnRva, std::uint32_t scanSpan,
	std::uint32_t fieldDisp) {
	return branch_contains_disp32(exe, fnRva, scanSpan, fieldDisp);
}

void collect_near_call_sites(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t endRva,
	std::vector<NearCallSite>* sites);

// Nth near call in [begin, begin+span) whose target passes exe_match_seh_routine (0 based).
bool nth_seh_call_target_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span, std::size_t index,
	std::uint32_t* outTargetRva);

// Gate call then test al, al (or similar) then second SEH call - battle secret console path.
bool find_seh_call_pair_after_u8_test(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget);

// push imm8 then next near call in window.
bool find_near_call_target_after_push_imm8(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::uint8_t imm8, std::uint32_t* outTargetRva);

// Single byte push reg immediately before call (e.g. push eax + call give_xp).
bool find_near_call_target_after_push_reg(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::uint8_t pushOpcode, bool sehTargetOnly, std::uint32_t* outTargetRva);

bool find_console_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva);

bool branch_has_field_marker(const ExeImageInfo& exe, std::uint32_t branch, std::uint32_t span,
	std::uint32_t fieldMarkerDisp);

bool collect_seh_callees_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::vector<std::uint32_t>* targets);

bool collect_near_callees_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::vector<std::uint32_t>* targets);

std::uint32_t next_near_call_site(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t limit);

} // namespace dynamic::scan

#endif