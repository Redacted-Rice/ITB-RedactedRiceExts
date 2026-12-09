#pragma once

#include "lua.hpp"

#include <cstdint>
#include <string>

namespace dynamic::console {

namespace utils {

int push_fail(lua_State* L, const char* entry, const std::string& err);

bool guarded_thiscall_0(void* fn, void* self);

bool guarded_thiscall_1(void* fn, void* self, std::uint32_t arg);

bool guarded_thiscall_3(void* fn, void* self, std::uint32_t arg0, std::uint32_t arg1, std::uint32_t arg2);

bool guarded_fastcall_0(void* fn, void* self);

// One uint32 pushed; callee pops 4 (game "xp" and similar).
bool guarded_stdcall_1(void* fn, std::uint32_t arg);

bool guarded_ach_add_with_name(std::uintptr_t stringCtorFn, void* achAddFn, void* profileAch, const char* name);

std::string seh_fault_message(const char* what);

bool checked_name(lua_State* L, int index, const char* /*entry*/, const char** out, std::string& err);

int invoke_map_thiscall_0(lua_State* L, bool bound, std::uintptr_t fn, const char* entry);

int invoke_profile_thiscall_0(lua_State* L, std::uintptr_t actionFn, const char* entry);

} // namespace utils
} // namespace dynamic::console