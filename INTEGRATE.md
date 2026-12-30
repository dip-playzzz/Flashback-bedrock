# Wiring in the Android View button (untested, never compiled)

1. Copy `java/`, `src/ui/`, `tools/build_ui_dex.sh`, `LICENSE` and `NOTICE` into the repo.
2. In `xmake.lua`, inside the target:

       add_files("src/ui/AndroidUi.cpp")
       add_includedirs("build/gen")
       before_build(function () os.execv("sh", {"tools/build_ui_dex.sh"}) end)

3. Keep the `JavaVM*` passed to `PLMod_Load`, and in the `FrameEvent` subscriber
   (`ReplayRuntime.cpp`) call `flashback::ui::frame(vm);`.
4. Build with `REQUIRE_UI_DEX=1`, `ANDROID_HOME` set, and `javac` and `python3` installed.
5. README: change the license to Apache-2.0, keeping the BedrockReplay MIT credit.
   Replace any GPL headers in files that are entirely yours.
