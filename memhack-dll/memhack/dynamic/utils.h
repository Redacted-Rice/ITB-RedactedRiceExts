#ifndef DYNAMIC_UTILS_H
#define DYNAMIC_UTILS_H

#include <cstddef>
#include <cstdint>

bool read_u8(uintptr_t addr, uint8_t& out);

bool read_s32(uintptr_t addr, int32_t& out);

bool is_readable(uintptr_t addr, size_t len);

// Near call E8 rel32 at codeAddr; 0 if not a valid readable near call.
uintptr_t call_target_at(uintptr_t codeAddr);

// Same VA or same RVA relative to imageBase.
bool same_code_addr(uintptr_t a, uintptr_t b, uintptr_t imageBase);

bool is_near_call_to(uintptr_t at, uintptr_t target, uintptr_t imageBase);

#endif