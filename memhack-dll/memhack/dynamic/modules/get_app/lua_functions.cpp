#include "stdafx.h"
#include "lua_functions.h"
#include "resolve.h"
#include "../../../lua_helpers.h"
#include "../../../log.h"
#include "../../../safememory.h"

#include <cstdio>
#include <string>

namespace dynamic::get_app {

namespace {

constexpr std::uint32_t kOffAppGamePtr = 0x18;

std::string s_lastLoggedFailure;
std::uintptr_t s_lastLoggedApp = 0;

void log_get_app_failure(lua_State* L, const std::string& err) {
	if (!L) {
		return;
	}
	if (err == s_lastLoggedFailure) {
		return;
	}
	s_lastLoggedFailure = err;
	log(L, std::string("[GetApp] getApp failed: ") + err);
}

void log_get_app_success(lua_State* L, std::uintptr_t app) {
	if (!L) {
		return;
	}
	s_lastLoggedFailure.clear();
	if (app == s_lastLoggedApp) {
		return;
	}
	s_lastLoggedApp = app;

	const std::uintptr_t gameField = app + kOffAppGamePtr;
	char buf[256];
	void* const gamePtr = reinterpret_cast<void*>(gameField);
	if (SafeMemory::is_access_allowed(gamePtr, sizeof(std::uint32_t), false)) {
		std::uint32_t game = 0;
		std::memcpy(&game, reinterpret_cast<const void*>(gameField), sizeof(game));
		std::snprintf(buf, sizeof(buf), "[GetApp] getApp ok App*=0x%X GameMap*=0x%X (App+0x18)",
			static_cast<unsigned>(app), game);
	} else {
		std::snprintf(buf, sizeof(buf), "[GetApp] getApp ok App*=0x%X GameMap*=unreadable (App+0x18); %s",
			static_cast<unsigned>(app),
			SafeMemory::format_access_denial(gamePtr, sizeof(std::uint32_t), false).c_str());
	}
	log(L, buf);
}

int lua_get_app(lua_State* L) {
	std::uintptr_t app = 0;
	std::string err;
	if (!GetApp::get_app(&app, err)) {
		log_get_app_failure(L, err);
		lua_pushnil(L);
		lua_pushstring(L, err.c_str());
		return 2;
	}
	log_get_app_success(L, app);
	lua_pushinteger(L, static_cast<lua_Integer>(app));
	return 1;
}

} // namespace

void add_lua_functions(lua_State* L) {
	lua_rawset_cfunction(L, "getApp", lua_get_app);
	lua_rawset_cfunction(L, "isGetAppBound", lua_singleton_is_bound<GetApp>);
	lua_rawset_cfunction(L, "logGetAppBindings", lua_singleton_log_bindings<GetApp>);
}

} // namespace dynamic::get_app