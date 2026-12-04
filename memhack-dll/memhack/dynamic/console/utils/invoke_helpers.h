#pragma once

#include "lua.hpp"

#include <cstdint>
#include <string>

namespace dynamic::console {

struct Sites;

namespace utils {

int push_fail(lua_State* L, const char* entry, const std::string& err);

bool require_sites(lua_State* L, std::string& err, const Sites** out);

bool game_map_addr(lua_State* L, std::uintptr_t* out, std::string& err);

bool read_dword(const void* ptr, std::uint32_t* out);

bool guarded_thiscall_0(void* fn, void* self);

bool guarded_thiscall_1(void* fn, void* self, std::uint32_t arg);

bool guarded_ach_add_with_name(std::uintptr_t stringCtorFn, void* achAddFn, void* profileAch, const char* name);

bool guarded_profile_getter(void* fn, const void* msStringWords, void** out);

std::string seh_fault_message(const char* what);

bool checked_name(lua_State* L, int index, const char* /*entry*/, const char** out, std::string& err);

} // namespace utils
} // namespace dynamic::console