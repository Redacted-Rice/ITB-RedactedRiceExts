#include "stdafx.h"
#include "invoke_helpers.h"
#include "../console.h"
#include "../../invoke_error.h"
#include "../../common/string_ctor.h"
#include "../../../memory.h"
#include "../../../safememory.h"

#include <cstring>

namespace dynamic::console::utils {

int push_fail(lua_State* L, const char* entry, const std::string& err) {
	return dynamic::push_invoke_failure(L, std::string("console.") + entry + ": " + err);
}

bool require_sites(lua_State* /*L*/, std::string& err, const Sites** out) {
	if (!is_bound()) {
		err = "not_bound; refusing native call (call dynamic:bind() first)";
		return false;
	}
	*out = sites();
	if (*out == nullptr) {
		err = "not_bound (no sites); refusing native call";
		return false;
	}
	return true;
}

bool game_map_addr(lua_State* L, std::uintptr_t* out, std::string& err) {
	const std::uintptr_t game = userdata_addr_from_global(L, "Game");
	if (game < 0x10000) {
		err = "global Game userdata unavailable or invalid engine address";
		return false;
	}
	*out = game;
	return true;
}

bool read_dword(const void* ptr, std::uint32_t* out) {
	if (!SafeMemory::is_access_allowed(const_cast<void*>(ptr), sizeof(std::uint32_t), false)) {
		return false;
	}
	std::memcpy(out, ptr, sizeof(*out));
	return true;
}

namespace {

using ThiscallVoid = void(__thiscall*)(void* self);
using ThiscallUInt1 = void(__thiscall*)(void* self, unsigned int arg);
using ProfileGetterFn = void*(__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
	std::uint32_t);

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

bool guarded_ach_add_with_name(const std::uintptr_t stringCtorFn, void* achAddFn, void* profileAch, const char* name) {
	clear_invoke_state();
	__try {
		dynamic::common::string_ctor::invoke_thiscall_1_with_cstr_on_stack(stringCtorFn,
		                                                                   reinterpret_cast<std::uintptr_t>(achAddFn),
		                                                                   profileAch, name);
		return true;
	} __except (invoke_seh_filter(GetExceptionInformation())) {
		return false;
	}
}

bool guarded_profile_getter(void* fn, const void* msStringWords, void** out) {
	clear_invoke_state();
	const auto* words = static_cast<const std::uint32_t*>(msStringWords);
	__try {
		*out = reinterpret_cast<ProfileGetterFn>(fn)(words[0], words[1], words[2], words[3], words[4], words[5]);
		return true;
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

} // namespace dynamic::console::utils