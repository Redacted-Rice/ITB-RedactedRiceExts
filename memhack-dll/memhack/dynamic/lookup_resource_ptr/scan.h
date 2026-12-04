#ifndef LOOKUP_RESOURCE_PTR_SCAN_H
#define LOOKUP_RESOURCE_PTR_SCAN_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lookup_resource_ptr {

std::vector<uintptr_t> find_string_in_range(uintptr_t start, size_t size, const char* needle, size_t needleLen);

std::vector<uintptr_t> find_imm32_in_range(uintptr_t start, size_t size, uint32_t value);

uintptr_t guess_function_start(uintptr_t addr, uintptr_t textStart, uintptr_t minAddr);

bool function_body_calls_target(uintptr_t funcStart, size_t maxScanBytes, uintptr_t rangeEnd,
	uintptr_t targetEntry);

} // namespace lookup_resource_ptr

#endif