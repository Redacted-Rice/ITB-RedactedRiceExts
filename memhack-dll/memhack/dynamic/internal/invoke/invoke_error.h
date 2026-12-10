#ifndef DYNAMIC_INVOKE_ERROR_H
#define DYNAMIC_INVOKE_ERROR_H

#include <cstdint>
#include <string>

struct lua_State;

namespace dynamic {

void set_invoke_error(const char* err);
void set_invoke_error(const std::string& err);

void clear_invoke_state();

void set_invoke_exception(std::uint32_t code, void* faultAddress = nullptr);

std::uint32_t invoke_last_exception_code();

void* invoke_last_fault_address();

int invoke_seh_filter(void* exceptionPointers);

std::string format_invoke_fault();

const char* invoke_last_error();

// Failed native invoke entrypoint: nil, err (two Lua return values)
int push_invoke_failure(lua_State* L, const char* err);

int push_invoke_failure(lua_State* L, const std::string& err);

} // namespace dynamic

#endif