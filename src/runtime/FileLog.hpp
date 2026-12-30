#pragma once

#include <atomic>
#include <filesystem>

namespace bedrocktools::log {

// Directory for flashback.log (the mod's data folder, next to replays/). Falls back to
// /sdcard/games/FlashbackBedrock if it cannot be written.
void setDirectory(const std::filesystem::path& directory);

// Writes to logcat (tag "FlashbackBedrock") and appends to flashback.log in the replay folder
// (default /sdcard/games/FlashbackBedrock/flashback.log, rotated at ~1 MB), so a log can be shared
// without logcat.
// Number of upcoming client packets (received/sent) the network hooks should log. The
// ResourcePacksInfo hook refills it, so the packet flow right after a handshake is visible in the log.
std::atomic_int& packetBudget();

int fileDescriptor(); // of the open flashback.log, or -1

void write(int priority, const char* format, ...) __attribute__((format(printf, 2, 3)));

}
