#pragma once

#include <cstdint>

// Addresses used in the C++ side for searching. Mirrors the memhack structs

// Offsets from Game
constexpr std::uint32_t kGameExploreMapDisp = 0x4;
constexpr std::uint32_t kGameIslandVectorBeginDisp = 0x4 + 0x1F4;
constexpr std::uint32_t kGameIslandVectorEndDisp = 0x4 + 0x1F8;
constexpr std::uint32_t kGameRichResourcesFieldDisp = 0x5624 + 0x2DB0;

// Offsets from map
constexpr std::uint32_t kMapStateDisp = 0x5230;
constexpr std::uint32_t kMapStateDone = 4;
constexpr std::uint32_t kMapFinalFlagDisp = 0x5340;

// Offsets from Console
constexpr std::uint32_t kConsoleResourcesFieldDisp = 0x2DB0;
constexpr std::uint32_t kProfileAchievementsFieldDisp = 0x70;