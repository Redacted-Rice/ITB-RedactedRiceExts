#pragma once

#include "lua.hpp"

#include <cstdint>
#include <string>

namespace dynamic::console {

namespace utils {

int push_fail(lua_State* L, const char* entry, const std::string& err);

bool game_map_addr(lua_State* L, std::uintptr_t* out, std::string& err);

bool read_dword(const void* ptr, std::uint32_t* out);

bool guarded_thiscall_0(void* fn, void* self);

bool guarded_thiscall_1(void* fn, void* self, std::uint32_t arg);

// One uint32 pushed; callee pops 4 (game "xp" and similar).
bool guarded_stdcall_1(void* fn, std::uint32_t arg);

bool guarded_ach_add_with_name(std::uintptr_t stringCtorFn, void* achAddFn, void* profileAch, const char* name);

bool guarded_profile_getter(void* fn, const void* msStringWords, void** out);

// Active save profile via bound GameProfileGetter("") .
bool resolve_active_profile(lua_State* L, void** outProfile, std::string& err);

bool game_map_object(lua_State* L, std::uint8_t** outMap, std::string& err);

std::string seh_fault_message(const char* what);

bool checked_name(lua_State* L, int index, const char* /*entry*/, const char** out, std::string& err);

int invoke_map_thiscall_0(lua_State* L, bool bound, std::uintptr_t fn, const char* entry);

int invoke_profile_thiscall_0(lua_State* L, std::uintptr_t actionFn, const char* entry);

} // namespace utils
} // namespace dynamic::console