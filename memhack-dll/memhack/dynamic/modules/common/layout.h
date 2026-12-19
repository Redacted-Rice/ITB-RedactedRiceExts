#pragma once

#include <cstdint>

// GameMap (Lua global `Game` userdata).
constexpr std::uint32_t kGameExploreMapDisp = 0x4;
constexpr std::uint32_t kGameConsoleDisp = 0x5624;
constexpr std::uint32_t kGameBoardDisp = 0xC204;

// ExploreMap object (GameMap + kGameExploreMapDisp); memhack `GameStrategyMap`.
constexpr std::uint32_t kExploreMapIslandVectorBeginDisp = 0x1F4;
constexpr std::uint32_t kExploreMapIslandVectorEndDisp = 0x1F8;
constexpr std::uint32_t kExploreMapStateDisp = 0x5230;
constexpr std::uint32_t kExploreMapFinalFlagDisp = 0x5340;
constexpr std::uint32_t kExploreMapStateDone = 4u; // value at kExploreMapStateDisp when boss loop may stop

// Active profile object (from profile getter).
constexpr std::uint32_t kProfileAchievementsFieldDisp = 0x70;

// Battle board object (GameMap + kGameBoardDisp); in-mission battle console `this`.
constexpr std::uint32_t kBattleSize = 0x45CCu;
constexpr std::uint32_t kBattleMissionDisp = 0x04u;
constexpr std::uint32_t kBattleWinKindDisp = 0xFC8u;
constexpr std::uint32_t kBattleWinFlagDisp = 0x1904u;
constexpr std::uint32_t kBattleWinKindExpected = 3u;
// Battle dispatcher passes this stack arg to the kill handler (push imm8 before call).
constexpr std::uint32_t kBattleKillStackArg = 6u;
// BoardPlayer fields referenced by native secret console gate/act (bind time handler verify only).
constexpr std::uint32_t kBattleSecretGateFieldDisp = 0xFD4u;
constexpr std::uint32_t kBattleSecretCompleteDisp = 0x458Cu;