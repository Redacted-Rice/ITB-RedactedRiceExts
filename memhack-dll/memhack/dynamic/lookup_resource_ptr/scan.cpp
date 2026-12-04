#include "stdafx.h"
#include "scan.h"
#include "../utils.h"
#include "../../safememory.h"

#include <cstring>

namespace lookup_resource_ptr {

namespace {

size_t clamp_scan_end(uintptr_t funcStart, size_t maxScanBytes, uintptr_t rangeEnd) {
	uintptr_t end = funcStart + maxScanBytes;
	if (end > rangeEnd) {
		end = rangeEnd;
	}
	if (end <= funcStart) {
		return 0;
	}
	return end - funcStart;
}

// Search for call functions to get addresses to other fns
size_t collect_call_targets(uintptr_t funcStart, size_t maxScanBytes, uintptr_t rangeEnd,
	std::vector<uintptr_t>& outTargets) {
	outTargets.clear();
	size_t span = clamp_scan_end(funcStart, maxScanBytes, rangeEnd);
	for (size_t off = 0; off + 5 <= span; ++off) {
		const uintptr_t p = funcStart + off;
		uint8_t op = 0;
		if (!read_u8(p, op) || op != 0xE8) {
			continue;
		}
		const uintptr_t target = call_target_at(p);
		if (target != 0) {
			outTargets.push_back(target);
		}
	}
	return outTargets.size();
}

} // namespace

// Searches for a string in the range
std::vector<uintptr_t> find_string_in_range(uintptr_t start, size_t size, const char* needle, size_t needleLen) {
	std::vector<uintptr_t> hits;
	if (!needle || needleLen == 0 || size < needleLen) {
		return hits;
	}
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(start), size, false)) {
		return hits;
	}

	const uint8_t* data = reinterpret_cast<const uint8_t*>(start);
	const size_t limit = size - needleLen;
	for (size_t i = 0; i <= limit; ++i) {
		if (memcmp(data + i, needle, needleLen) == 0) {
			hits.push_back(start + i);
		}
	}
	return hits;
}

// Finds a 32 bit value in the range
std::vector<uintptr_t> find_imm32_in_range(uintptr_t start, size_t size, uint32_t value) {
	std::vector<uintptr_t> hits;
	if (size < sizeof(uint32_t)) {
		return hits;
	}
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(start), size, false)) {
		return hits;
	}

	const size_t limit = size - sizeof(uint32_t);
	for (size_t offset = 0; offset <= limit; ++offset) {
		uint32_t dword;
		memcpy(&dword, reinterpret_cast<const void*>(start + offset), sizeof(dword));
		if (dword == value) {
			hits.push_back(start + offset);
		}
	}
	return hits;
}

// Tries to find the start of a function the addr is in the middle of by searching backwards
// for typical function start byte sequences
uintptr_t guess_function_start(uintptr_t addr, uintptr_t textStart, uintptr_t minAddr) {
	if (addr < textStart) {
		return addr;
	}
	uintptr_t scanMin = addr > 0x1000 ? addr - 0x1000 : textStart;
	if (scanMin < minAddr) {
		scanMin = minAddr;
	}
	if (scanMin < textStart) {
		scanMin = textStart;
	}

	for (uintptr_t p = addr; p >= scanMin; --p) {
		if (!is_readable(p, 16)) {
			continue;
		}
		const uint8_t* b = reinterpret_cast<const uint8_t*>(p);
		// push ebp; mov ebp, esp
		if (b[0] == 0x55 && b[1] == 0x8B && b[2] == 0xEC) {
			return p;
		}
		// push esi; mov esi, ecx / esi, esi
		// e.g. fastcall / thiscall prologues
		if (b[0] == 0x56 && b[1] == 0x8B && (b[2] == 0xF1 || b[2] == 0xF6)) {
			return p;
		}
		// push -1
		// skip when it is bytes 3–4 of a standard 55 8B EC … 6A FF prologue
		if (b[0] == 0x6A && b[1] == 0xFF) {
			if (p >= 3) {
				const uint8_t* pre = b - 3;
				if (pre[0] == 0x55 && pre[1] == 0x8B && pre[2] == 0xEC) {
					continue;
				}
			}
			return p;
		}
	}
	return addr;
}

// Check if the function calls the function at the target address
bool function_body_calls_target(uintptr_t funcStart, size_t maxScanBytes, uintptr_t rangeEnd,
	uintptr_t targetEntry) {
	std::vector<uintptr_t> targets;
	collect_call_targets(funcStart, maxScanBytes, rangeEnd, targets);
	for (uintptr_t t : targets) {
		if (t == targetEntry) {
			return true;
		}
	}
	return false;
}

} // namespace lookup_resource_ptr