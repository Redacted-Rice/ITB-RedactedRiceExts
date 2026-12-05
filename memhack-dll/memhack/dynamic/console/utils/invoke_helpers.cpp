#include "stdafx.h"
#include "invoke_helpers.h"
#include "../layout.h"
#include "../../invoke_error.h"
#include "../../common/string_ctor.h"
#include "../../common/game_profile_getter.h"
#include "../../../memory.h"
#include "../../../safememory.h"

#include <cstring>

namespace dynamic::console::utils {

int push_fail(lua_State* L, const char* entry, const std::string& err) {
	return dynamic::push_invoke_failure(L, std::string("console.") + entry + ": " + err);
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

bool game_map_object(lua_State* L, std::uint8_t** outMap, std::string& err) {
	std::uintptr_t game = 0;
	if (!game_map_addr(L, &game, err)) {
		return false;
	}
	auto* map = reinterpret_cast<std::uint8_t*>(game + kGameExploreMapDisp);
	if (!SafeMemory::is_access_allowed(map, 0x5400, false)) {
		err = "map object (Game+0x4) is not readable; refusing native call";
		return false;
	}
	*outMap = map;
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
using StdcallUInt1 = void(__stdcall*)(unsigned int arg);
using ProfileGetterFn = void*(__cdecl*)(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
	std::uint32_t);

struct MsStringByValue {
	std::uint32_t words[6];
};

MsStringByValue empty_string() {
	MsStringByValue s{};
	s.words[5] = 15;
	return s;
}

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

bool resolve_active_profile(lua_State* L, void** outProfile, std::string& err) {
	(void)L;
	auto& profileGetter = dynamic::common::game_profile_getter::GameProfileGetter::instance();
	if (!profileGetter.is_bound()) {
		err = "profile getter not_bound; refusing native call";
		return false;
	}
	const std::uintptr_t profileGetterFn = profileGetter.fn();
	if (profileGetterFn == 0) {
		err = "profile getter unavailable";
		return false;
	}

	const MsStringByValue empty = empty_string();
	void* profile = nullptr;
	if (!guarded_profile_getter(reinterpret_cast<void*>(profileGetterFn), &empty, &profile)) {
		err = seh_fault_message("profile getter");
		return false;
	}
	if (!profile || reinterpret_cast<std::uintptr_t>(profile) < 0x10000) {
		err = "profile object unavailable (no active save?)";
		return false;
	}
	if (!SafeMemory::is_access_allowed(profile, 0x40, false)) {
		err = "profile object is not readable; refusing native call";
		return false;
	}
	*outProfile = profile;
	return true;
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

int invoke_map_thiscall_0(lua_State* L, bool bound, std::uintptr_t fn, const char* entry) {
	if (!bound || fn == 0) {
		return push_fail(L, entry, "handler not_bound; refusing native call");
	}
	std::string err;
	std::uint8_t* map = nullptr;
	if (!game_map_object(L, &map, err)) {
		return push_fail(L, entry, err);
	}
	if (!guarded_thiscall_0(reinterpret_cast<void*>(fn), map)) {
		return push_fail(L, entry, seh_fault_message(entry));
	}
	lua_pushboolean(L, 1);
	return 1;
}

int invoke_profile_thiscall_0(lua_State* L, std::uintptr_t actionFn, const char* entry) {
	if (actionFn == 0) {
		return push_fail(L, entry, "handler not_bound; refusing native call");
	}
	std::string err;
	void* profile = nullptr;
	if (!resolve_active_profile(L, &profile, err)) {
		return push_fail(L, entry, err);
	}
	if (!guarded_thiscall_0(reinterpret_cast<void*>(actionFn), profile)) {
		return push_fail(L, entry, seh_fault_message(entry));
	}
	lua_pushboolean(L, 1);
	return 1;
}

} // namespace dynamic::console::utils

