#pragma once

namespace bedrocktools::log {

// Writes to logcat (tag "FlashbackBedrock") and appends to flashback.log in the replay folder
// (default /sdcard/games/FlashbackBedrock/flashback.log, rotated at ~1 MB), so a log can be shared
// without logcat.
void write(int priority, const char* format, ...) __attribute__((format(printf, 2, 3)));

}
