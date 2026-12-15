#include "stdafx.h"
#include "guarded_invoke.h"
#include "invoke_error.h"
#include "../../modules/common/string_ctor.h"

namespace dynamic {

void* guarded_invoke(GuardedInvokeFn fn, void* userData) {
	if (!fn) {
		return nullptr;
	}
	clear_invoke_state();
	void* result = nullptr;
	__try {
		result = fn(userData);
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return nullptr;
	}
	return result;
}

namespace {

using ThiscallVoid = void(__thiscall*)(void* self);
using ThiscallUInt1 = void(__thiscall*)(void* self, unsigned int arg);
using ThiscallUInt3 = void(__thiscall*)(void* self, unsigned int, unsigned int, unsigned int);
using FastcallVoid = void(__fastcall*)(void* ecx);
using FastcallU8 = std::uint8_t(__fastcall*)(void* ecx);
using StdcallUInt1 = void(__stdcall*)(unsigned int arg);

} // namespace

bool guarded_thiscall_0(void* fn, void* self) {
	clear_invoke_state();
	__try {
		reinterpret_cast<ThiscallVoid>(fn)(self);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_thiscall_1(void* fn, void* self, const std::uint32_t arg) {
	clear_invoke_state();
	__try {
		reinterpret_cast<ThiscallUInt1>(fn)(self, arg);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_thiscall_3(void* fn, void* self, const std::uint32_t arg0, const std::uint32_t arg1,
	const std::uint32_t arg2) {
	clear_invoke_state();
	__try {
		reinterpret_cast<ThiscallUInt3>(fn)(self, arg0, arg1, arg2);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_fastcall_0(void* fn, void* self) {
	clear_invoke_state();
	__try {
		reinterpret_cast<FastcallVoid>(fn)(self);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_fastcall_u8(void* fn, void* self, std::uint8_t* outRet) {
	if (!outRet) {
		return false;
	}
	clear_invoke_state();
	__try {
		*outRet = reinterpret_cast<FastcallU8>(fn)(self);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_stdcall_1(void* fn, const std::uint32_t arg) {
	clear_invoke_state();
	__try {
		reinterpret_cast<StdcallUInt1>(fn)(arg);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_ach_add_with_name(const std::uintptr_t stringCtorFn, void* achAddFn, void* profileAch, const char* name) {
	clear_invoke_state();
	__try {
		return common::string_ctor::call_thiscall_int_string_1c(
			reinterpret_cast<std::uintptr_t>(achAddFn), profileAch, stringCtorFn, name) != 0;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

std::string seh_fault_message(const char* what) {
	return std::string(what) + " faulted inside the game (" + format_invoke_fault()
	       + "); caught by SEH, nothing else was run";
}

} // namespace dynamic