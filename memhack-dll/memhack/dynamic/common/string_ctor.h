#ifndef DYNAMIC_COMMON_STRING_CTOR_H
#define DYNAMIC_COMMON_STRING_CTOR_H

#include "../binding_status.h"

#include <cstddef>
#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic::common::string_ctor {

constexpr std::size_t kStackBytes = 0x18;

void bind(dynamic::BindingReport& report, lua_State* L = nullptr);

bool is_bound();

void log_bound_sites(lua_State* L);

std::uintptr_t fn();

// Filled during bind from null_resource_anchor (same scan as ctor discovery).
std::uintptr_t init_fn();

std::uintptr_t resolver_fn();

std::uintptr_t image_base();

std::uintptr_t ensure_fn(std::string& err, lua_State* L = nullptr);

void from_cstr(std::uintptr_t ctorFn, void* stackBuffer, const char* cstr);

// Uses fn() from bind. Caller must ensure is_bound().
void from_cstr_bound(void* stackBuffer, const char* cstr);

void invoke_thiscall_1_with_cstr_on_stack(std::uintptr_t ctorFn, std::uintptr_t fn, void* self, const char* cstr);

} // namespace dynamic::common::string_ctor

#endif