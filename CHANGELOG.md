# Changelog

## 0.3.7 - build fix + handshake diagnostics

- Build fix: process_vm_readv is only declared from Android API 23, so the CI (lower default API) failed on 0.3.6.
  It is now called through syscall(__NR_process_vm_readv, ...), which compiles at any API level.
- flashback.log also records what happens after a replay world starts: each handshake hook call
  ("hook ResourcePacksInfo/ResourcePackStack ..."), whether the recorded packet replaced the game's
  ("replay handshake: ... replaced=..."), the result of "content::prepare", the first 80 client packets
  received/sent after the handshake ("client received/sent packet id=...") and the first local-player ticks
  during loading. Meant to find why loading stops at "Replay network handler ready". No behaviour change.

## 0.3.6 - BlockSource slot check

- When a recording starts, flashback.log gets one line: "BlockSource check: dimension=..., slot53 -> ..., slot37 -> ...".
  It names the C++ types returned by BlockSource vtable slots 53 (used as getChunkSource) and 37 (also a small
  field getter), so we can tell which slot returns the ChunkSource. Reads are crash-safe (process_vm_readv).

## 0.3.5 - wrong vtable slot for dimension id

- Disassembly of the 26.66 library shows BlockSource vtable slot 18 (used as getDimensionId) is actually a chunk-area
  check taking an AABB and a bool. The recorder called it with no arguments. The recorder now identifies the dimension
  from its concrete class (Overworld 0, Nether 1, The End 2) instead of calling that slot.
- Verified: BlockSource slot 64 (fireBlockChanged) and its 9-argument layout match the hook.

## 0.3.4 - data folder in Android/media

- Recordings (replays/) and flashback.log now live in
  /storage/emulated/0/Android/media/<launcher package>/FlashbackBedrock/ (package taken from the running process,
  default org.levimc.launcher), because the launcher has no all-files permission but may write its own media folder.
  If that folder is not writable the mod falls back to its config folder.
- Recordings made by older versions stay in the old folder; copy them into the new replays/ folder to list them.

## 0.3.3 - log location

- flashback.log is now written to the mod's config folder (the same place recordings are saved, next to replays/),
  with /sdcard/games/FlashbackBedrock as a fallback. The first line of each session shows the folder used.

## 0.3.2 - log file

- All FlashbackBedrock log lines are also appended to /sdcard/games/FlashbackBedrock/flashback.log (rotated at
  about 1 MB to flashback.old.log), so a log can be shared without logcat.

## 0.3.1 - loading diagnostics

- Logcat (tag FlashbackBedrock) prints "replay load: ..." while a replay is preparing (on every status change and
  every 3 s): state, level initialised, network handler, local player, HUD seen closed, snapshot progress.
- Loading and advanced-editor headers now say FLASHBACK BEDROCK.

## 0.3.0 - Launcher menu integration

Added
- LeviLauncher Mod Menu module "Recordings" (on/off switch) with two settings: show the top-left pill,
  show the record button on the pause screen.
- A launcher-drawn "Recordings" HUD button, so it can be moved in the launcher's own HUD/control editor.
  It opens the Recordings screen.
- Pause screen: a Start / Stop / Resume recording button (no more /record commands needed).
- Registration uses dlopen/dlsym on the already-loaded libpreloader.so; if the launcher lacks the API the mod
  still loads and the ImGui pill keeps working. Logcat tag FlashbackBedrock, lines starting "modmenu:".

Known issues
- Not device-tested. Unknown whether the launcher HUD button is visible on the title screen, and whether saved
  settings are re-applied at startup (defaults: on).
- Recording start/stop run on the launcher's touch thread; stopping saves the file there.
- third_party/levilauncher-sdk headers: upstream license not verified (see its README).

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
