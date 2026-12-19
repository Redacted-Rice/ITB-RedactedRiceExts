#ifndef DYNAMIC_GUARDED_INVOKE_H
#define DYNAMIC_GUARDED_INVOKE_H

#include <cstdint>
#include <string>

namespace dynamic {

using GuardedInvokeFn = void* (*)(void* userData);

void* guarded_invoke(GuardedInvokeFn fn, void* userData);

bool guarded_thiscall_0(void* fn, void* self);

bool guarded_thiscall_1(void* fn, void* self, std::uint32_t arg);

bool guarded_thiscall_3(void* fn, void* self, std::uint32_t arg0, std::uint32_t arg1, std::uint32_t arg2);

bool guarded_fastcall_0(void* fn, void* self);

bool guarded_fastcall_u8(void* fn, void* self, std::uint8_t* outRet);

// One uint32 pushed; callee pops 4 (game "xp" and similar).
bool guarded_stdcall_1(void* fn, std::uint32_t arg);

bool guarded_ach_add_with_name(std::uintptr_t stringCtorFn, void* achAddFn, void* profileAch, const char* name);

std::string seh_fault_message(const char* what);

} // namespace dynamic

#endif