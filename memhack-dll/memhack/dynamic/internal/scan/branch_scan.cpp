#include "stdafx.h"
#include "branch_scan.h"
#include "exe_scan.h"

#include <cstring>

namespace dynamic::scan {

namespace {

constexpr const char* kTextSection = ".text";

bool clip_text_span(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t span,
	std::uint32_t* outBegin, std::uint32_t* outSpan) {
	return exe_clip_rva_span(exe, kTextSection, beginRva, span, outBegin, outSpan);
}

bool clip_text_end(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t endRva,
	std::uint32_t* outBegin, std::uint32_t* outEnd) {
	return exe_clip_rva_range(exe, kTextSection, beginRva, endRva, outBegin, outEnd);
}

} // namespace

bool branch_contains_disp32(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span, std::uint32_t disp) {
	std::uint32_t textBegin = 0;
	std::uint32_t textSpan = 0;
	if (!clip_text_span(exe, begin, span, &textBegin, &textSpan)) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint8_t le[4] = {
		static_cast<std::uint8_t>(disp),
		static_cast<std::uint8_t>(disp >> 8),
		static_cast<std::uint8_t>(disp >> 16),
		static_cast<std::uint8_t>(disp >> 24),
	};
	for (std::uint32_t i = 0; i + 4 <= textSpan; ++i) {
		if (std::memcmp(base + textBegin + i, le, 4) == 0) {
			return true;
		}
	}
	return false;
}

bool find_console_branch_body(const ExeImageInfo& exe, std::uint32_t pushRefRva, std::uint32_t* bodyRva) {
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	if (!bodyRva || !exe_rva_readable(exe, pushRefRva, 1) || base[pushRefRva] != 0x68) {
		return false;
	}
	std::uint32_t windowSpan = 0;
	std::uint32_t windowBegin = pushRefRva;
	if (!clip_text_span(exe, pushRefRva, 0x55u, &windowBegin, &windowSpan) || windowSpan < 12) {
		return false;
	}
	const std::uint32_t limit = windowBegin + windowSpan;
	for (std::uint32_t rva = pushRefRva + 5; rva + 12 < limit; ++rva) {
		if (base[rva] != 0x83 || base[rva + 1] != 0xC4 || base[rva + 2] != 0x18) {
			continue;
		}
		std::uint32_t scan = rva + 3;
		const std::uint32_t scanEnd = rva + 18;
		while (scan + 2 < scanEnd) {
			if (base[scan] == 0x83 && base[scan + 1] == 0xEC && base[scan + 2] == 0x18 && scan + 5 < limit &&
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
				if (op == 0x0F && scan + 8 < limit) {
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
				if (op == 0x0F && scan + 8 < limit) {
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

bool branch_has_field_marker(const ExeImageInfo& exe, std::uint32_t branch, std::uint32_t span,
	std::uint32_t fieldMarkerDisp) {
	if (fieldMarkerDisp == 0) {
		return true;
	}
	return branch_contains_disp32(exe, branch, span, fieldMarkerDisp);
}

void collect_near_call_sites(const ExeImageInfo& exe, std::uint32_t beginRva, std::uint32_t endRva,
	std::vector<NearCallSite>* sites) {
	if (!sites || endRva <= beginRva) {
		return;
	}
	std::uint32_t textBegin = beginRva;
	std::uint32_t textEnd = endRva;
	if (!clip_text_end(exe, beginRva, endRva, &textBegin, &textEnd)) {
		return;
	}
	sites->clear();
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = textBegin; rva + 5 <= textEnd; ++rva) {
		if (base[rva] != 0xE8) {
			continue;
		}
		const std::uint32_t tgt = exe_decode_near_call_rva(exe, rva);
		if (tgt != 0) {
			sites->push_back({ rva, tgt });
		}
	}
}

namespace {

bool window_contains_u8_result_test(const ExeImageInfo& exe, std::uint32_t from, std::uint32_t to) {
	if (to <= from) {
		return false;
	}
	std::uint32_t textFrom = from;
	std::uint32_t textTo = to;
	if (!clip_text_end(exe, from, to, &textFrom, &textTo)) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = textFrom; rva + 2 <= textTo; ++rva) {
		// test al, al / test al, bl — common after char-returning fastcall gate
		if (base[rva] == 0x84 && (base[rva + 1] == 0xC0 || base[rva + 1] == 0xC3 || base[rva + 1] == 0xDB)) {
			return true;
		}
	}
	return false;
}

} // namespace

bool nth_seh_call_target_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span, std::size_t index,
	std::uint32_t* outTargetRva) {
	if (!outTargetRva || span < 5) {
		return false;
	}
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, begin, begin + span, &sites);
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

bool find_seh_call_pair_after_u8_test(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::uint32_t maxBytesAfterFirstCall, std::uint32_t* outFirstTarget, std::uint32_t* outSecondTarget) {
	if (!outFirstTarget || !outSecondTarget || span < 5) {
		return false;
	}
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, begin, begin + span, &sites);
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
			if (!window_contains_u8_result_test(exe, first.siteRva + 5u, second.siteRva)) {
				continue;
			}
			*outFirstTarget = first.targetRva;
			*outSecondTarget = second.targetRva;
			return true;
		}
	}
	return false;
}

bool find_near_call_target_after_push_imm8(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::uint8_t imm8, std::uint32_t* outTargetRva) {
	if (!outTargetRva || span < 7) {
		return false;
	}
	std::uint32_t textBegin = 0;
	std::uint32_t textSpan = 0;
	if (!clip_text_span(exe, begin, span, &textBegin, &textSpan) || textSpan < 7) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t end = textBegin + textSpan;
	for (std::uint32_t rva = textBegin; rva + 7 <= end; ++rva) {
		if (base[rva] != 0x6A || base[rva + 1] != imm8) {
			continue;
		}
		for (std::uint32_t scan = rva + 2; scan + 5 <= end; ++scan) {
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

bool find_near_call_target_after_push_reg(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::uint8_t pushOpcode, bool sehTargetOnly, std::uint32_t* outTargetRva) {
	if (!outTargetRva || span < 6) {
		return false;
	}
	std::uint32_t textBegin = 0;
	std::uint32_t textSpan = 0;
	if (!clip_text_span(exe, begin, span, &textBegin, &textSpan) || textSpan < 6) {
		return false;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	const std::uint32_t end = textBegin + textSpan;
	for (std::uint32_t rva = textBegin + 1; rva + 5 <= end; ++rva) {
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

bool collect_seh_callees_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::vector<std::uint32_t>* targets) {
	if (!targets || span < 5) {
		return false;
	}
	targets->clear();
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, begin, begin + span, &sites);
	for (const NearCallSite& site : sites) {
		if (exe_match_seh_routine(exe, site.targetRva)) {
			targets->push_back(site.targetRva);
		}
	}
	return !targets->empty();
}

bool collect_near_callees_in_window(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t span,
	std::vector<std::uint32_t>* targets) {
	if (!targets || span < 5) {
		return false;
	}
	targets->clear();
	std::vector<NearCallSite> sites;
	collect_near_call_sites(exe, begin, begin + span, &sites);
	for (const NearCallSite& site : sites) {
		targets->push_back(site.targetRva);
	}
	return !targets->empty();
}

std::uint32_t next_near_call_site(const ExeImageInfo& exe, std::uint32_t begin, std::uint32_t limit) {
	std::uint32_t textBegin = begin;
	std::uint32_t textEnd = limit;
	if (!clip_text_end(exe, begin, limit, &textBegin, &textEnd)) {
		return 0;
	}
	const auto* base = reinterpret_cast<const std::uint8_t*>(exe.base);
	for (std::uint32_t rva = textBegin; rva + 5 <= textEnd; ++rva) {
		if (base[rva] == 0xE8) {
			return rva;
		}
	}
	return 0;
}

} // namespace dynamic::scan