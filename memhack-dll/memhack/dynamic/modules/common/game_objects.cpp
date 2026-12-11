#include "stdafx.h"
#include "game_objects.h"
#include "layout.h"
#include "../../../memory.h"
#include "../../../safememory.h"

#include <cstring>

namespace dynamic::common::game_objects {

bool read_dword(const void* ptr, std::uint32_t* out) {
	if (!SafeMemory::is_access_allowed(const_cast<void*>(ptr), sizeof(std::uint32_t), false)) {
		return false;
	}
	std::memcpy(out, ptr, sizeof(*out));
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

bool explore_map(lua_State* L, std::uint8_t** outMap, std::string& err) {
	std::uintptr_t game = 0;
	if (!game_map_addr(L, &game, err)) {
		return false;
	}
	auto* map = reinterpret_cast<std::uint8_t*>(game + kGameExploreMapDisp);
	if (!SafeMemory::is_access_allowed(map, 0x5400, false)) {
		err = "ExploreMap (Game+0x4) is not readable; refusing native call";
		return false;
	}
	*outMap = map;
	return true;
}

bool battle_object(lua_State* L, void** outBattle, std::string& err) {
	std::uintptr_t mapBase = 0;
	if (L == nullptr || !game_map_addr(L, &mapBase, err)) {
		err = "global Game userdata unavailable for battle resolve";
		return false;
	}
	std::uint32_t battlePtr = 0;
	if (!read_dword(reinterpret_cast<void*>(mapBase + kGameBoardDisp), &battlePtr) || battlePtr < 0x10000) {
		err = "battle pointer null (no mission?)";
		return false;
	}
	auto* battle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(battlePtr));
	if (!SafeMemory::is_access_allowed(battle, kBattleSize, false)) {
		err = "battle object not readable at expected size";
		return false;
	}
	*outBattle = battle;
	return true;
}

bool mission_object(lua_State* L, void** outMission, std::string& err) {
	void* battle = nullptr;
	if (!battle_object(L, &battle, err)) {
		return false;
	}
	std::uint32_t missionPtr = 0;
	if (!read_dword(static_cast<std::uint8_t*>(battle) + kBattleMissionDisp, &missionPtr) || missionPtr < 0x10000) {
		err = "mission pointer null";
		return false;
	}
	auto* mission = reinterpret_cast<void*>(static_cast<std::uintptr_t>(missionPtr));
	if (!SafeMemory::is_access_allowed(mission, 0x100, false)) {
		err = "mission object not readable";
		return false;
	}
	*outMission = mission;
	return true;
}

bool gameplay_console(lua_State* L, void** outConsole, std::string& err) {
	std::uintptr_t game = 0;
	if (!game_map_addr(L, &game, err)) {
		return false;
	}
	auto* console = reinterpret_cast<void*>(game + kGameConsoleDisp);
	if (!SafeMemory::is_access_allowed(console, 0x3000, false)) {
		err = "GameplayConsole (Game+0x5624) is not readable";
		return false;
	}
	*outConsole = console;
	return true;
}

} // namespace dynamic::common::game_objects