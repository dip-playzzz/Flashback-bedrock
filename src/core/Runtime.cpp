#include <android/log.h>
#include <string>
#include <cstdio>
#include "runtime/FileLog.hpp"
#include "bedrocktools/Version.hpp"
#include "runtime/ModMenuBridge.hpp"
#include "replay/ReplayUi.hpp"
#include "Runtime.hpp"
#include "GameHooks.hpp"
#include "core/memory/Hooks.hpp"
#include "replay/ReplayRuntime.hpp"
#include "replay/ReplayRecorder.hpp"
#include <bedrocktools/memory/Signatures.hpp>
#include <atomic>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <mutex>

namespace bedrocktools::core {
namespace {
std::atomic_bool enabled = false;
std::atomic_bool resolved = false;
std::atomic_bool installed = false;
std::mutex resolveMutex;
std::mutex installMutex;
thread_local bool resolvingFromDlopen = false;
void* (*dlopenOriginal)(const char*, int) = nullptr;
bedrocktools::hooks::Handle dlopenHook = nullptr;

class ResolveGuard {
public:
    ResolveGuard() : mPrevious(resolvingFromDlopen) { resolvingFromDlopen = true; }
    ~ResolveGuard() { resolvingFromDlopen = mPrevious; }
private:
    bool mPrevious;
};

void* dlopenDetour(const char* filename, int flags) {
    void* handle = dlopenOriginal ? dlopenOriginal(filename, flags) : nullptr;
    if (handle && filename && !resolvingFromDlopen) {
        auto minecraftName = "libminecraftpe.so";
        if (std::strstr(filename, minecraftName)) Runtime::get().minecraftLoaded();
    }
    return handle;
}
}

Runtime& Runtime::get() {
    static Runtime runtime;
    return runtime;
}

const std::filesystem::path& Runtime::resourceDirectory() const noexcept {
    return mResourceDirectory;
}

const std::filesystem::path& Runtime::configDirectory() const noexcept {
    return mConfigDirectory;
}

bool Runtime::resolveSignatures() {
    std::lock_guard lock(resolveMutex);
    if (resolved.load(std::memory_order_acquire)) return true;
    ResolveGuard guard;
    const bool ok = bedrocktools::memory::resolveAll({});
    resolved.store(ok, std::memory_order_release);
    return ok;
}

bool Runtime::install() {
    std::lock_guard lock(installMutex);
    if (installed.load(std::memory_order_acquire)) return true;
    if (!resolved.load(std::memory_order_acquire) && !resolveSignatures()) {
        bedrocktools::log::write(ANDROID_LOG_ERROR, "install: signature resolution failed");
        return false;
    }
    if (!gamehooks::install()) {
        bedrocktools::log::write(ANDROID_LOG_ERROR, "install: gamehooks::install failed");
        return false;
    }
    if (!replay::ReplayRuntime::get().install()) {
        bedrocktools::log::write(ANDROID_LOG_ERROR, "install: ReplayRuntime::install failed");
        gamehooks::uninstall();
        return false;
    }
    installed.store(true, std::memory_order_release);
    return true;
}

void Runtime::minecraftLoaded() {
    if (!resolveSignatures()) return;
    if (enabled.load(std::memory_order_acquire)) install();
}

namespace {

// The launcher has no all-files permission, but every app may write to its own Android/media/<package> folder.
// Use <that>/FlashbackBedrock for recordings and logs; fall back to the mod's config folder if it is not writable.
std::filesystem::path pickDataDirectory(const std::filesystem::path& fallback) {
    std::string package = "org.levimc.launcher";
    if (std::FILE* file = std::fopen("/proc/self/cmdline", "r")) {
        char buffer[256] = {};
        std::fread(buffer, 1, sizeof(buffer) - 1, file);
        std::fclose(file);
        std::string name(buffer);
        const auto colon = name.find(':');
        if (colon != std::string::npos) name.resize(colon);
        if (name.find('.') != std::string::npos && name.find('/') == std::string::npos) package = name;
    }
    const std::filesystem::path media = std::filesystem::path("/storage/emulated/0/Android/media") / package / "FlashbackBedrock";
    std::error_code error;
    std::filesystem::create_directories(media, error);
    const auto probe = media / ".write_test";
    bool writable = false;
    if (std::FILE* file = std::fopen(probe.c_str(), "w")) {
        writable = true;
        std::fclose(file);
        std::filesystem::remove(probe, error);
    }
    return writable ? media : fallback;
}

}  // namespace

bool Runtime::load(JavaVM* vm, const PLModInfo* info) {
    if (!vm || !info || info->size < sizeof(PLModInfo) || !info->mod_root_path) return false;
    const std::filesystem::path root(info->mod_root_path);
    mModId = info->mod_id ? info->mod_id : "";
    mResourceDirectory = root / "resources";
    mConfigDirectory = root / "config";
    std::error_code error;
    std::filesystem::create_directories(mConfigDirectory, error);
    const auto dataDirectory = pickDataDirectory(mConfigDirectory);
    bedrocktools::log::setDirectory(dataDirectory);
    bedrocktools::log::write(ANDROID_LOG_INFO, "FlashbackBedrock %s loaded (mod id '%s'), data folder %s",
        std::string(bedrocktools::Version).c_str(), mModId.c_str(), dataDirectory.c_str());
    replay::ReplayRecorder::get().setStorageDirectory(dataDirectory);
    GlossSetLog(false);
    GlossInit(false);
    auto minecraftName = "libminecraftpe.so";
    void* minecraft = dlopen(minecraftName, RTLD_NOW | RTLD_NOLOAD);
    if (minecraft) {
        resolveSignatures();
        dlclose(minecraft);
        return true;
    }
    auto dlName = "libdl.so";
    auto openName = "dlopen";
    bedrocktools::hooks::LibraryHandle libdl = bedrocktools::hooks::openLibrary(dlName);
    if (!libdl) return true;
    void* symbol = reinterpret_cast<void*>(bedrocktools::hooks::symbol(libdl, openName));
    if (symbol) dlopenHook = bedrocktools::hooks::install(symbol, reinterpret_cast<void*>(dlopenDetour), reinterpret_cast<void**>(&dlopenOriginal));
    bedrocktools::hooks::closeLibrary(libdl);
    return true;
}

void Runtime::registerLauncherMenu() {
    modmenu::registerAll(mModId, [] { replay::ReplayUi::get().requestBrowserOpen(); });
}

bool Runtime::enable() {
    enabled.store(true, std::memory_order_release);
    registerLauncherMenu();
    replay::ReplayRuntime::get().setEnabled(true);
    if (!resolved.load(std::memory_order_acquire)) {
        auto name = "libminecraftpe.so";
        void* minecraft = dlopen(name, RTLD_NOW | RTLD_NOLOAD);
        if (!minecraft) return true;
        const bool ok = resolveSignatures();
        dlclose(minecraft);
        if (!ok) {
            bedrocktools::log::write(ANDROID_LOG_ERROR, "enable: signature resolution failed");
            return false;
        }
    }
    return install();
}

bool Runtime::disable() {
    enabled.store(false, std::memory_order_release);
    modmenu::unregisterAll();
    replay::ReplayRuntime::get().setEnabled(false);
    return true;
}

bool Runtime::unload() {
    enabled.store(false, std::memory_order_release);
    modmenu::unregisterAll();
    replay::ReplayRuntime::get().setEnabled(false);
    replay::ReplayRuntime::get().uninstall();
    gamehooks::uninstall();
    installed.store(false, std::memory_order_release);
    if (dlopenHook) {
        bedrocktools::hooks::remove(dlopenHook);
        dlopenHook = nullptr;
        dlopenOriginal = nullptr;
    }
    bedrocktools::memory::clear();
    resolved.store(false, std::memory_order_release);
    return true;
}

}
