#include "WindUiLibrary.hpp"

#include <android/log.h>
#include <dlfcn.h>

namespace bedrockreplay::windui {
namespace {

// WindUIBE's exported C ABI (see WindUI.h in https://github.com/RealBatu20/WindUIBE, MIT).
struct Api {
    int (*isReady)() = nullptr;
    int (*nextId)() = nullptr;
    int (*command)(const char*, const char*, int) = nullptr;
    void (*on)(int, Callback, void*) = nullptr;
    void (*off)(int) = nullptr;
    void (*open)() = nullptr;
    void (*close)() = nullptr;
    void (*setOverlaySize)(int, int) = nullptr;
    bool resolved = false;
    bool complete = false;
};

Api& api() {
    static Api instance;
    if (!instance.resolved) {
        instance.resolved = true;
        auto sym = [](const char* name) { return dlsym(RTLD_DEFAULT, name); };
        instance.isReady = reinterpret_cast<int (*)()>(sym("WindUI_IsReady"));
        instance.nextId = reinterpret_cast<int (*)()>(sym("WindUI_NextId"));
        instance.command = reinterpret_cast<int (*)(const char*, const char*, int)>(sym("WindUI_Command"));
        instance.on = reinterpret_cast<void (*)(int, Callback, void*)>(sym("WindUI_On"));
        instance.off = reinterpret_cast<void (*)(int)>(sym("WindUI_Off"));
        instance.open = reinterpret_cast<void (*)()>(sym("WindUI_Open"));
        instance.close = reinterpret_cast<void (*)()>(sym("WindUI_Close"));
        instance.setOverlaySize = reinterpret_cast<void (*)(int, int)>(sym("WindUI_SetOverlaySize"));
        instance.complete = instance.isReady && instance.nextId && instance.command && instance.on && instance.off
            && instance.open && instance.close && instance.setOverlaySize;
        __android_log_print(instance.complete ? ANDROID_LOG_INFO : ANDROID_LOG_WARN, "FlashbackBedrock",
            instance.complete ? "WindUIBE found: Recordings can use the WindUI library"
                              : "WindUIBE not available: using the built-in library");
    }
    return instance;
}

class DlsymBackend final : public Backend {
public:
    bool ready() override {
        Api& a = api();
        return a.complete && a.isReady() != 0;
    }
    int nextId() override { return api().nextId(); }
    void command(const char* method, const std::string& payloadJson, bool persistent) override {
        api().command(method, payloadJson.c_str(), persistent ? 1 : 0);
    }
    void on(int id, Callback callback, void* userdata) override { api().on(id, callback, userdata); }
    void off(int id) override { api().off(id); }
    void open() override { api().open(); }
    void close() override { api().close(); }
    void setOverlaySize(int widthDp, int heightDp) override { api().setOverlaySize(widthDp, heightDp); }
};

}  // namespace

Backend& systemBackend() {
    static DlsymBackend backend;
    return backend;
}

}  // namespace bedrockreplay::windui
