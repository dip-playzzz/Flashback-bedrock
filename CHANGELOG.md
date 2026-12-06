# Changelog

## 0.2.5 - Optional WindUIBE Recordings library (based on 0.2.3)

Added
- The Recordings library can be shown through **WindUIBE** (https://github.com/RealBatu20/WindUIBE, MIT), a separate
  LeviLauncher mod. It is optional and not bundled: flashback-bedrock finds its C functions at runtime with dlsym.
  Each recording is a section with Play, Edit camera, Rename (input + Save name) and Delete (confirmation dialog);
  the window also has Sort (Newest / Name), Refresh and Import replay. Status messages appear as WindUI notifications.
- Automatic fallback: if WindUIBE is not installed, not ready, or "library-ui.txt" next to editor-settings.txt contains
  `imgui`, the existing ImGui library opens exactly as before. The back button still closes the library.
- src/replay/WindUiLibrary.hpp/.cpp (client + dlsym backend) and host tests: tests/windui_library_test.cpp,
  tests/check_json.py (see the header of the test for the commands).

Changed
- ReplayUi::playEntry() is the former "playRecording" lambda, now shared by both library UIs. No behaviour change.
- Replay settings are untouched: editor-settings.txt, the replay folder and the .playback format are unchanged.

Not verified
- Never run on a device. WindUIBE itself reports that on-device behaviour is unverified, and thumbnails are not shown
  in the WindUI library (its image element accepts only https URLs). Logic and JSON are tested on a PC with a mock
  backend; ReplayUi.cpp was only syntax-checked with stub headers.

## 0.2.3 - Recordings pill, no resource pack

Changed
- The bundled resource pack (and its big title-screen button) is removed. The mod now draws a small
  "Recordings" pill itself, top-left, whenever no HUD or pause menu is open and nothing is recording/replaying.
- The packaged .levipack no longer contains resources/minecraft_resource_packs.
- Logcat (tag FlashbackBedrock) prints "screen flags hud=.. menu=.. pause=.." whenever the launcher's screen
  flags change, to help restrict the pill to the main screen.

Known issues
- The pill uses only the launcher's HUD/pause flags, so it may also show on other non-world screens
  (settings, play, store). Not yet restricted to the title screen.
- A resource pack installed by an older version may remain on the device and still show the old button.

## 0.2.2 - UI: Recordings screen

Changed
- Replay library restyled as "Recordings": centered rounded panel, dark blue-grey palette (also applied to the
  rest of the in-replay UI), date groups (Today / Yesterday / Earlier), one row per recording with play, delete and
  options buttons. Options menu has Play, Edit camera, Rename. Footer: Close, Import, Refresh.
- Title-screen button text renamed to "Recordings" (still the big button; small pill not done yet).

Removed
- Split details pane and per-row thumbnails (thumbnail files are still written).

## 0.2.1 - Minecraft Bedrock 1.26.66.01_RC0

Fixed
- Mod no longer fails to enable on 26.66: BlockSource::fireBlockChanged and getDimensionId hook
  addresses updated (0x1037b558 / 0x1037163c, both +0x548 from the old build).
- Free camera works again (confirmed on device).

Added
- Logcat tag "FlashbackBedrock": names the failing signature or install step.
- Symbols are no longer stripped from the build.

Known issues
- If a hook ever fails to install, the cleanup path can crash inside GlossHook (hook delete).
- Most vtable indices / struct offsets in include/bedrocktools/sdk are not verified for 26.66.
  Verified so far: signatures (56/56), BlockSource vtable slots 18 and 64, LevelRendererPlayer camera fields.

## 0.2.0 (fork of BedrockReplay 0.1.4) - target: Minecraft Bedrock 1.26.66.01_RC0

Changed
- Renamed project/targets: FlashbackBedrock, libFlashbackBedrock.so, FlashbackBedrock.levipack.
  Replay folder is now /sdcard/games/FlashbackBedrock (move old replays from .../BedrockReplay to keep them).
- New resource-pack UUIDs so the fork can be installed next to BedrockReplay.
- License: GPL-3.0-or-later; original MIT notice kept.
- Signatures (src/runtime/SignaturePatterns.hpp), checked against libminecraftpe.so 1.26.66.01_RC0
  (SHA-256 a696368983080442e88f829893cc6602c0fa01608d01351fb4102dc7406f9098):
  - 54 of 56 already matched exactly once, unchanged.
  - LevelDtor: an ADRP instruction byte changed (90 -> F0); now wildcarded.
  - ReplayLoadedResourceDtor: two identical-shape functions now exist; pinned to the one whose calls go to
    ReplayInternedStringDtor by matching its BL word (36 BB 95 95). This pin is build-specific and will need
    refreshing on the next game update.
  - Result: 56/56 unique (tools/verify_signatures.py).

Added
- tools/verify_signatures.py: reproduces the scanner's uniqueness rule against any libminecraftpe.so.

Not verified (could not be checked without a disassembler or a device)
- Hard-coded vtable indices and struct offsets in include/bedrocktools/sdk/offsets/* and Offsets.hpp
  (for example ClientInstance::mLevelRenderer = 0x1B8, LevelGetPlayerList = 320).
  A matching signature does not prove a field did not move.
- No build was attempted (no NDK/network here) and nothing was run on a device.
