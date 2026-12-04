#include "stdafx.h"
#include "invoke_error.h"
#include "lua.hpp"

#include <cstdio>

namespace dynamic {

namespace {

thread_local std::string g_lastInvokeErrorStorage;
thread_local const char* g_lastInvokeError = nullptr;
thread_local std::uint32_t g_lastInvokeExceptionCode = 0;
thread_local void* g_lastInvokeFaultAddress = nullptr;

} // namespace

void clear_invoke_state() {
	g_lastInvokeExceptionCode = 0;
	g_lastInvokeFaultAddress = nullptr;
	set_invoke_error(nullptr);
}

void set_invoke_error(const char* err) {
	if (!err) {
		g_lastInvokeErrorStorage.clear();
		g_lastInvokeError = nullptr;
		return;
	}
	g_lastInvokeErrorStorage = err;
	g_lastInvokeError = g_lastInvokeErrorStorage.c_str();
}

void set_invoke_error(const std::string& err) {
	g_lastInvokeErrorStorage = err;
	g_lastInvokeError = g_lastInvokeErrorStorage.c_str();
}

void set_invoke_exception(const std::uint32_t code, void* faultAddress) {
	g_lastInvokeExceptionCode = code;
	g_lastInvokeFaultAddress = faultAddress;
	set_invoke_error(std::string("invoke_exception_0x") + std::to_string(code));
}

std::uint32_t invoke_last_exception_code() {
	return g_lastInvokeExceptionCode;
}

void* invoke_last_fault_address() {
	return g_lastInvokeFaultAddress;
}

int invoke_seh_filter(void* exceptionPointers) {
	auto* info = static_cast<EXCEPTION_POINTERS*>(exceptionPointers);
	if (info && info->ExceptionRecord) {
		set_invoke_exception(static_cast<std::uint32_t>(info->ExceptionRecord->ExceptionCode),
		                     info->ExceptionRecord->ExceptionAddress);
	}
	return EXCEPTION_EXECUTE_HANDLER;
}

std::string format_invoke_fault() {
	char buffer[80];
	const std::uint32_t code = g_lastInvokeExceptionCode;
	_snprintf(buffer, sizeof(buffer), "code 0x%08X at 0x%08X", static_cast<unsigned>(code),
	          static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(g_lastInvokeFaultAddress)));
	buffer[sizeof(buffer) - 1] = '\0';
	return buffer;
}

const char* invoke_last_error() {
	return g_lastInvokeError;
}

int push_invoke_failure(lua_State* L, const char* err) {
	lua_pushnil(L);
	lua_pushstring(L, err ? err : "unknown");
	return 2;
}

int push_invoke_failure(lua_State* L, const std::string& err) {
	return push_invoke_failure(L, err.c_str());
}

} // namespace dynamic