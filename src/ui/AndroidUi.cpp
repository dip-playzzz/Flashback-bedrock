// SPDX-License-Identifier: Apache-2.0
#include "AndroidUi.hpp"
#include "replay/ReplayPlayer.hpp"
#include "UiDex.inc"
#include <cstring>

namespace flashback::ui {
namespace {
jclass bridge{};
jmethodID updateId{}, takeId{};
bool failed{};

bool ok(JNIEnv* e) {
    if (!e->ExceptionCheck()) return true;
    e->ExceptionDescribe();
    e->ExceptionClear();
    return false;
}

bool load(JNIEnv* e) {
    if (kUiDexSize < 64) return false;
    jclass at = e->FindClass("android/app/ActivityThread");
    jobject app = e->CallStaticObjectMethod(at, e->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;"));
    if (!ok(e) || !app) return false;
    jobject parent = e->CallObjectMethod(app, e->GetMethodID(e->GetObjectClass(app), "getClassLoader", "()Ljava/lang/ClassLoader;"));
    jobject buffer = e->NewDirectByteBuffer(const_cast<unsigned char*>(kUiDex), kUiDexSize);
    jclass lc = e->FindClass("dalvik/system/InMemoryDexClassLoader");
    jobject loader = e->NewObject(lc, e->GetMethodID(lc, "<init>", "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V"), buffer, parent);
    if (!ok(e) || !loader) return false;
    jobject cls = e->CallObjectMethod(loader, e->GetMethodID(lc, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;"),
        e->NewStringUTF("com.flashback.ui.UiBridge"));
    if (!ok(e) || !cls) return false;
    bridge = static_cast<jclass>(e->NewGlobalRef(cls));
    updateId = e->GetStaticMethodID(bridge, "update", "(ZZ)V");
    takeId = e->GetStaticMethodID(bridge, "takeAction", "()Ljava/lang/String;");
    return ok(e);
}
}

void frame(JavaVM* vm) {
    if (failed || !vm) return;
    JNIEnv* e{};
    bool attached = false;
    if (vm->GetEnv(reinterpret_cast<void**>(&e), JNI_VERSION_1_6) != JNI_OK) {
        if (vm->AttachCurrentThread(&e, nullptr) != JNI_OK) return;
        attached = true;
    }
    if (e->PushLocalFrame(16) == JNI_OK) {
        if (!bridge && !load(e)) failed = true;
        if (!failed) {
            using bedrocktools::replay::ReplayPlayer;
            auto& player = ReplayPlayer::get();
            auto text = static_cast<jstring>(e->CallStaticObjectMethod(bridge, takeId));
            if (ok(e) && text) {
                const char* raw = e->GetStringUTFChars(text, nullptr);
                if (raw && std::strcmp(raw, "toggle") == 0) {
                    if (player.state() == ReplayPlayer::State::Playing) player.pause();
                    else if (player.state() == ReplayPlayer::State::Paused) player.resume();
                }
                if (raw) e->ReleaseStringUTFChars(text, raw);
            }
            static unsigned count = 0;
            if (count++ % 10 == 0) {
                const auto s = player.state();
                const bool playing = s == ReplayPlayer::State::Playing;
                e->CallStaticVoidMethod(bridge, updateId,
                    static_cast<jboolean>(playing || s == ReplayPlayer::State::Paused), static_cast<jboolean>(playing));
                ok(e);
            }
        }
        e->PopLocalFrame(nullptr);
    }
    if (attached) vm->DetachCurrentThread();
}
}
