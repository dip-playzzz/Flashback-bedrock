#include "runtime/FileLog.hpp"

#include <android/log.h>

#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <system_error>

namespace bedrocktools::log {

std::atomic_int& packetBudget() {
    static std::atomic_int budget{0};
    return budget;
}

namespace {

constexpr const char* Folder = "/sdcard/games/FlashbackBedrock";
constexpr std::uintmax_t MaxBytes = 1024 * 1024;

std::mutex gMutex;
std::filesystem::path gDirectory;
std::FILE* gFile = nullptr;
bool gTried = false;

bool tryOpen(const std::filesystem::path& folder) {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path path = folder / "flashback.log";
    const auto size = std::filesystem::file_size(path, ec);
    if (!ec && size > MaxBytes) {
        std::filesystem::rename(path, folder / "flashback.old.log", ec);
    }
    gFile = std::fopen(path.c_str(), "a");
    if (gFile) {
        std::fprintf(gFile, "---- session start (%s) ----\n", folder.c_str());
        std::fflush(gFile);
    }
    return gFile != nullptr;
}

void openLocked() {
    if (gFile || gTried) return;
    gTried = true;
    if (!gDirectory.empty() && tryOpen(gDirectory)) return;
    tryOpen(Folder);
}

}  // namespace

int fileDescriptor() {
    std::scoped_lock lock(gMutex);
    openLocked();
    return gFile ? fileno(gFile) : -1;
}

void setDirectory(const std::filesystem::path& directory) {
    std::scoped_lock lock(gMutex);
    if (gFile) {
        std::fclose(gFile);
        gFile = nullptr;
    }
    gDirectory = directory;
    gTried = false;
}

void write(int priority, const char* format, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    __android_log_write(priority, "FlashbackBedrock", buffer);

    std::scoped_lock lock(gMutex);
    openLocked();
    if (!gFile) return;
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char stamp[24];
    std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &local);
    std::fprintf(gFile, "%s %c %s\n", stamp, priority >= ANDROID_LOG_ERROR ? 'E' : 'I', buffer);
    std::fflush(gFile);
}

}
