# flashback-bedrock

> **Fork notice.** flashback-bedrock is a fork of [BedrockReplay](https://github.com/) 0.1.4 (MIT, (c) 2026 Light),
> updated for Minecraft Bedrock **1.26.66** and licensed **GPL-3.0-or-later**. The original MIT notice is kept in
> `LICENSE-BedrockReplay-MIT`; see `NOTICE` and `CHANGELOG.md`.
> The fork is **untested on a device**: verify before relying on it. Run `tools/verify_signatures.py libminecraftpe.so`
> after every game update to see which signatures broke.

## Introduction

flashback-bedrock is an open-source native replay mod for Minecraft Bedrock on Android, made for [LeviLauncher](https://github.com/LiteLDev/LeviLauncher-Android). It allows players to record gameplay, watch replays, create cinematic camera paths, and export videos directly from Minecraft.

## Features

- Client-side gameplay recording and playback
- Replay management and importing
- Free camera and player POV switching
- Timeline controls and replay seeking
- Advanced replay editor with cinematic camera paths
- Customizable camera movement and settings
- Direct MP4 video export with landscape and portrait presets
- Native C++20 implementation built for LeviLauncher and Preloader

## System Requirements

- 64-bit ARM Android device (`arm64-v8a`)
- [LeviLauncher](https://github.com/LiteLDev/LeviLauncher-Android)
- A Minecraft Bedrock version supported by the flashback-bedrock release you are using

## Installation

1. Install LeviLauncher.
2. Download the latest `FlashbackBedrock.levipack` release.
3. Import the package from LeviLauncher's mod manager and enable it.
4. Launch Minecraft through LeviLauncher.

## Commands

| Command | Description |
|---|---|
| `/record start` | Start or resume recording |
| `/record pause` | Pause recording |
| `/record stop` | Stop and save the recording |

## Development Setup

Requirements:

- Android NDK r28c
- xmake
- Python 3

Build for Android ARM64:

```sh
xmake f -y -p android -a arm64-v8a -m release --ndk=/path/to/android-ndk-r28c
xmake -y
```

The release build produces `libFlashbackBedrock.so` and `FlashbackBedrock.levipack` in the xmake target directory.

The replay implementation is located under `src/replay`, while native hooks, runtime code, signatures, and Minecraft SDK headers are maintained separately. Signatures and offsets are version-specific and may require updating for newer Minecraft versions.

## Contributing

Pull requests are highly appreciated. Keep changes focused and test them against the intended Minecraft version before submitting.

## Contact

Discord: [discord.gg/rMgdpTFFVg](https://discord.gg/rMgdpTFFVg)

**Report Issues:** Open an issue in this GitHub repository.