#pragma once

#include <functional>
#include <string>

namespace bedrocktools::modmenu {

// Registers a "Recordings" module (on/off + two settings) and a movable "Recordings" HUD button with the
// LeviLauncher mod menu. Uses dlopen/dlsym on the already-loaded libpreloader.so, so the mod still loads
// (without the launcher menu) if the launcher does not provide the API.
bool registerAll(const std::string& modId, std::function<void()> openRecordings);
void unregisterAll();

bool moduleEnabled();
bool pillEnabled();
bool pauseButtonEnabled();

}
