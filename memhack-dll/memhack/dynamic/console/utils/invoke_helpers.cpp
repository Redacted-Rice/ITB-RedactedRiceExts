#include "stdafx.h"
#include "invoke_helpers.h"
#include "../../common/game_objects.h"
#include "../../invoke_error.h"
#include "../../common/string_ctor.h"

#include <cstring>

namespace dynamic::console::utils {

int push_fail(lua_State* L, const char* entry, const std::string& err) {
	return dynamic::push_invoke_failure(L, std::string("console.") + entry + ": " + err);
}

namespace {

using ThiscallVoid = void(__thiscall*)(void* self);
using ThiscallUInt1 = void(__thiscall*)(void* self, unsigned int arg);
using ThiscallUInt3 = void(__thiscall*)(void* self, unsigned int, unsigned int, unsigned int);
using FastcallVoid = void(__fastcall*)(void* ecx);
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
		return dynamic::common::string_ctor::call_thiscall_int_string_1c(
			reinterpret_cast<std::uintptr_t>(achAddFn), profileAch, stringCtorFn, name) != 0;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

std::string seh_fault_message(const char* what) {
	return std::string(what) + " faulted inside the game (" + format_invoke_fault()
	       + "); caught by SEH, nothing else was run";
}

bool checked_name(lua_State* L, const int index, const char* /*entry*/, const char** out, std::string& err) {
	const char* text = luaL_checkstring(L, index);
	const std::size_t len = std::strlen(text);
	if (len == 0 || len > 120) {
		err = "name must be 1..120 characters";
		return false;
	}
	for (std::size_t i = 0; i < len; ++i) {
		const auto c = static_cast<unsigned char>(text[i]);
		if (c < 0x20 || c > 0x7E) {
			err = "name must be printable ASCII";
			return false;
		}
	}
	*out = text;
	return true;
}

int invoke_map_thiscall_0(lua_State* L, const bool bound, const std::uintptr_t fn, const char* entry) {
	if (!bound || fn == 0) {
		return push_fail(L, entry, "handler not_bound; refusing native call");
	}
	std::string err;
	std::uint8_t* map = nullptr;
	if (!dynamic::common::game_objects::explore_map(L, &map, err)) {
		return push_fail(L, entry, err);
	}
	if (!guarded_thiscall_0(reinterpret_cast<void*>(fn), map)) {
		return push_fail(L, entry, seh_fault_message(entry));
	}
	lua_pushboolean(L, 1);
	return 1;
}

int invoke_profile_thiscall_0(lua_State* L, const std::uintptr_t actionFn, const char* entry) {
	if (actionFn == 0) {
		return push_fail(L, entry, "handler not_bound; refusing native call");
	}
	std::string err;
	void* profile = nullptr;
	if (!dynamic::common::game_objects::active_profile(L, &profile, err)) {
		return push_fail(L, entry, err);
	}
	if (!guarded_thiscall_0(reinterpret_cast<void*>(actionFn), profile)) {
		return push_fail(L, entry, seh_fault_message(entry));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::utils