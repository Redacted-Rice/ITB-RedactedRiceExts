#ifndef DYNAMIC_COMMON_GAME_OBJECTS_H
#define DYNAMIC_COMMON_GAME_OBJECTS_H

#include "lua.hpp"

#include <cstdint>
#include <string>

namespace dynamic::common::game_objects {

bool read_dword(const void* ptr, std::uint32_t* out);

// GameMap engine address (Lua global `Game` userdata).
bool game_map_addr(lua_State* L, std::uintptr_t* out, std::string& err);

// ExploreMap (GameMap + kGameExploreMapDisp).
bool explore_map(lua_State* L, std::uint8_t** outMap, std::string& err);

// In-mission battle board (dword at GameMap + kGameBoardDisp).
bool battle_object(lua_State* L, void** outBattle, std::string& err);

// Mission (battle + kBattleMissionDisp).
bool mission_object(lua_State* L, void** outMission, std::string& err);

// GameplayConsole (GameMap + kGameConsoleDisp).
bool gameplay_console(lua_State* L, void** outConsole, std::string& err);

// Active save profile via bound GameProfileGetter.
bool active_profile(lua_State* L, void** outProfile, std::string& err);

} // namespace dynamic::common::game_objects

#endif