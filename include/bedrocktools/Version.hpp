#pragma once

#include <cstdint>
#include <string_view>

namespace bedrocktools {

inline constexpr std::string_view Name = "FlashbackBedrock";
inline constexpr std::string_view Author = "flashback-bedrock contributors (fork of BedrockReplay by MrPokeG)";
inline constexpr std::string_view Description = "Flashback-style replay recording, playback, and export mod for Minecraft Bedrock (26.66).";
inline constexpr std::string_view Version = "0.2.2";
inline constexpr std::uint32_t SdkVersion = 1;
inline constexpr std::string_view RuntimeLibrary = "libFlashbackBedrock.so";

}
