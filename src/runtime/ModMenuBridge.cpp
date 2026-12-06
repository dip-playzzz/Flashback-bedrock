#include "runtime/ModMenuBridge.hpp"

#include "pl/ModMenu.hpp"

#include <android/log.h>
#include "runtime/FileLog.hpp"
#include <dlfcn.h>

#include <atomic>
#include <mutex>
#include <string_view>

namespace bedrocktools::modmenu {
namespace {

using RegisterModuleFn = bool (*)(const pl::modmenu::ModuleInfo&);
using RegisterButtonFn = bool (*)(const pl::modmenu::ButtonInfo&);
using UnregisterFn = void (*)(std::string_view);

constexpr const char* ModuleId = "flashbackbedrock.recordings";
constexpr const char* ButtonId = "flashbackbedrock.recordings.open";

std::mutex gMutex;
std::atomic_bool gModuleEnabled{true};
std::atomic_bool gPill{true};
std::atomic_bool gPauseButton{true};
bool gRegistered = false;
UnregisterFn gUnregisterModule = nullptr;
UnregisterFn gUnregisterButton = nullptr;

void logLine(int priority, const char* text) {
    bedrocktools::log::write(priority, "modmenu: %s", text);
}

bool parseBool(std::string_view value) {
    return value == "true" || value == "1";
}

}  // namespace

bool registerAll(const std::string& modId, std::function<void()> openRecordings) {
    std::scoped_lock lock(gMutex);
    if (gRegistered) return true;
    if (modId.empty()) {
        logLine(ANDROID_LOG_ERROR, "no mod id from launcher; menu not registered");
        return false;
    }
    void* handle = dlopen("libpreloader.so", RTLD_NOW | RTLD_NOLOAD);
    if (!handle) {
        logLine(ANDROID_LOG_ERROR, "libpreloader.so not loaded; launcher menu unavailable");
        return false;
    }
    auto registerModule = reinterpret_cast<RegisterModuleFn>(dlsym(handle, "_ZN2pl7modmenu14registerModuleERKNS0_10ModuleInfoE"));
    auto registerButton = reinterpret_cast<RegisterButtonFn>(dlsym(handle, "_ZN2pl7modmenu14registerButtonERKNS0_10ButtonInfoE"));
    gUnregisterModule = reinterpret_cast<UnregisterFn>(dlsym(handle, "_ZN2pl7modmenu16unregisterModuleENSt6__ndk117basic_string_viewIcNS1_11char_traitsIcEEEE"));
    gUnregisterButton = reinterpret_cast<UnregisterFn>(dlsym(handle, "_ZN2pl7modmenu16unregisterButtonENSt6__ndk117basic_string_viewIcNS1_11char_traitsIcEEEE"));
    dlclose(handle);
    if (!registerModule || !registerButton || !gUnregisterModule || !gUnregisterButton) {
        logLine(ANDROID_LOG_ERROR, "launcher menu symbols not found");
        return false;
    }

    pl::modmenu::ModuleInfo module;
    module.moduleId = ModuleId;
    module.displayName = "Recordings";
    module.description = "Record and replay gameplay";
    module.modId = modId;
    module.defaultEnabled = true;
    module.hideInHudEditor = false;
    pl::modmenu::ConfigEntry pill;
    pill.key = "pill";
    pill.displayName = "Show Recordings pill (top-left)";
    pill.type = pl::modmenu::ConfigType::Toggle;
    pill.defaultValue = "true";
    pl::modmenu::ConfigEntry pause;
    pause.key = "pauseButton";
    pause.displayName = "Show record button on pause screen";
    pause.type = pl::modmenu::ConfigType::Toggle;
    pause.defaultValue = "true";
    module.configs = {pill, pause};
    module.onToggle = [](std::string_view, bool enabled) { gModuleEnabled.store(enabled, std::memory_order_release); };
    module.onConfigChanged = [](std::string_view, std::string_view key, std::string_view value) {
        if (key == "pill") gPill.store(parseBool(value), std::memory_order_release);
        else if (key == "pauseButton") gPauseButton.store(parseBool(value), std::memory_order_release);
    };
    if (!registerModule(module)) {
        logLine(ANDROID_LOG_ERROR, "registerModule failed");
        return false;
    }

    pl::modmenu::ButtonInfo button;
    button.buttonId = ButtonId;
    button.moduleId = ModuleId;
    button.modId = modId;
    button.displayName = "Recordings";
    button.label = "Recordings";
    button.behavior = pl::modmenu::ButtonBehavior::Click;
    button.defaultVisible = true;
    button.stylePreset = pl::modmenu::ButtonStylePreset::Keycap;
    button.normalBgColor = 0xF0141B23u;
    button.activeBgColor = 0xF0263241u;
    button.borderColor = 0xFF26323Fu;
    button.textColor = 0xFFE7EDF3u;
    button.activeTextColor = 0xFF7BA6D8u;
    button.widthScale = 2.6f;
    button.heightScale = 1.0f;
    button.onEvent = [open = std::move(openRecordings)](std::string_view, pl::modmenu::ButtonEvent event, float) {
        if (event == pl::modmenu::ButtonEvent::Click && open) open();
    };
    if (!registerButton(button)) {
        logLine(ANDROID_LOG_ERROR, "registerButton failed");
        gUnregisterModule(ModuleId);
        return false;
    }
    gRegistered = true;
    logLine(ANDROID_LOG_INFO, "module and button registered");
    return true;
}

void unregisterAll() {
    std::scoped_lock lock(gMutex);
    if (!gRegistered) return;
    if (gUnregisterButton) gUnregisterButton(ButtonId);
    if (gUnregisterModule) gUnregisterModule(ModuleId);
    gRegistered = false;
}

bool moduleEnabled() { return gModuleEnabled.load(std::memory_order_acquire); }
bool pillEnabled() { return gPill.load(std::memory_order_acquire); }
bool pauseButtonEnabled() { return gPauseButton.load(std::memory_order_acquire); }

}
