#include "stdafx.h"
#include "utils.h"
#include "../safememory.h"

#include <cstring>

bool read_u8(uintptr_t addr, uint8_t& out) {
	if (!SafeMemory::is_access_allowed(reinterpret_cast<void*>(addr), 1, false)) {
		return false;
	}
	memcpy(&out, reinterpret_cast<const void*>(addr), 1);
	return true;
}

bool read_s32(uintptr_t addr, int32_t& out) {
	uint8_t b[4];
	for (int i = 0; i < 4; ++i) {
		if (!read_u8(addr + static_cast<uintptr_t>(i), b[i])) {
			return false;
		}
	}
	const uint32_t u = b[0] + (b[1] << 8) + (b[2] << 16) + (b[3] << 24);
	out = static_cast<int32_t>(u);
	return true;
}

bool is_readable(uintptr_t addr, size_t len) {
	return SafeMemory::is_access_allowed(reinterpret_cast<void*>(addr), len, false);
}

uintptr_t call_target_at(uintptr_t codeAddr) {
	uint8_t op = 0;
	if (!read_u8(codeAddr, op) || op != 0xE8) {
		return 0;
	}
	int32_t rel = 0;
	if (!read_s32(codeAddr + 1, rel)) {
		return 0;
	}
	return codeAddr + 5 + static_cast<uintptr_t>(static_cast<intptr_t>(rel));
}

bool same_code_addr(uintptr_t a, uintptr_t b, uintptr_t imageBase) {
	if (a == 0 || b == 0) {
		return false;
	}
	if (a == b) {
		return true;
	}
	return imageBase != 0 && (a - imageBase) == (b - imageBase);
}

bool is_near_call_to(uintptr_t at, uintptr_t target, uintptr_t imageBase) {
	uint8_t op = 0;
	if (!read_u8(at, op) || op != 0xE8) {
		return false;
	}
	return same_code_addr(call_target_at(at), target, imageBase);
}