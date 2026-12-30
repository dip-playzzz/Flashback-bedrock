// Changed by dip-playzzz (2026): vtable slots for 1.26.71.
#pragma once

#include <cstddef>

namespace bedrocktools::sdk::offsets {

namespace VTable {
inline constexpr std::size_t ClientInstance_getRegion = 13;
inline constexpr std::size_t BlockSource_getDimensionId = 17;
inline constexpr std::size_t BlockSource_clip = 51;
inline constexpr std::size_t BlockSource_getChunkSource = 53;
inline constexpr std::size_t BlockSource_fireBlockChanged = 64;
inline constexpr std::size_t ChunkSource_getExistingChunk = 4;
inline constexpr std::size_t ClientInstanceGetMinecraftGame = 58;
inline constexpr std::size_t ClientInstanceGetLocalPlayer = 14;
inline constexpr std::size_t ClientInstanceRequestLeaveGameAsync = 6;
inline constexpr std::size_t LevelGetPlayerList = 320;
}

namespace ClientInstance {
inline constexpr std::size_t mLevelRenderer = 0x1D0;
}

}
