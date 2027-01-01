# DeTiP: Viva Piñata: Trouble in Paradise Decompiled

A decompilation of *Viva Piñata: Trouble in Paradise* (Xbox 360) that runs natively on x64 with fully reconstructed source code that is readable.

> [!CAUTION]
> DeTiP is only partially playable, and **it's not recommended to play it yet**. Expect bugs, missing logic, and possible crashes, especially in multiplayer and cross-platform play. It's only been playtested up to level 17.
>
> If you do play and find a crash, please [submit an issue](https://github.com/SolarCookies/DeTiP/issues) and I'll look into it.



## AI Use

Unlike [ReTiP](https://github.com/SolarCookies/TiP-Recomp), this project uses AI on the code side to speed things up, most of the work is analysis and in general does not involve any creativity. I did 6% by hand in a year for the recomp, at that speed it would take me around 16 years. So rather then devote that much of my time to this project I utilized AI, All art and sounds in the decomp thats not in the base game is made by artists I've commissioned.

I understand if you don't want to play it because of the AI use on the code end, which is why the two projects have separate repos. ReTiP will stay AI free and will be archived for anyone to fork and continue.

## Builds

| Platform | CI | Download |
| --- | --- | --- |
| Windows (x64) | [![Windows](https://img.shields.io/github/check-runs/SolarCookies/DeTiP/v0.1?nameFilter=Windows&label=Windows&logo=github)](https://github.com/SolarCookies/DeTiP/actions/workflows/build.yml) | [`.zip`](https://github.com/SolarCookies/DeTiP/releases/download/v0.1/DeTiP-v0.1-windows-x64.zip) |
| Linux / Steam Deck (x64) | [![Linux](https://img.shields.io/github/check-runs/SolarCookies/DeTiP/v0.1?nameFilter=Linux&label=Linux&logo=github)](https://github.com/SolarCookies/DeTiP/actions/workflows/build.yml) | [`.AppImage`](https://github.com/SolarCookies/DeTiP/releases/download/v0.1/DeTiP-v0.1-linux-x64.AppImage) |
| macOS (Apple silicon) | [![macOS](https://img.shields.io/github/check-runs/SolarCookies/DeTiP/v0.1?nameFilter=Mac&label=macOS&logo=github)](https://github.com/SolarCookies/DeTiP/actions/workflows/build.yml) | [`.dmg`](https://github.com/SolarCookies/DeTiP/releases/download/v0.1/DeTiP-v0.1-mac-arm64.dmg) |
| Android (ARM64) | [![Android](https://img.shields.io/github/check-runs/SolarCookies/DeTiP/v0.1?nameFilter=Android&label=Android&logo=github)](https://github.com/SolarCookies/DeTiP/actions/workflows/build.yml) | [`.apk`](https://github.com/SolarCookies/DeTiP/releases/download/v0.1/DeTiP-v0.1-android-arm64.apk) |
| iPad | [![iPad](https://img.shields.io/github/check-runs/SolarCookies/DeTiP/v0.1?nameFilter=iPad&label=iPad&logo=github)](https://github.com/SolarCookies/DeTiP/actions/workflows/build.yml) | [`.ipa`](https://github.com/SolarCookies/DeTiP/releases/download/v0.1/DeTiP-v0.1-ios-arm64.ipa) |
| Switch | [![Switch](https://img.shields.io/github/check-runs/SolarCookies/DeTiP/v0.1?nameFilter=Switch&label=Switch&logo=github)](https://github.com/SolarCookies/DeTiP/actions/workflows/build.yml) | [`.nro`](https://github.com/SolarCookies/DeTiP/releases/download/v0.1/DeTiP-v0.1-switch.nro) |

The Android, iPad, and Switch versions are early and don't play movies yet. A passing badge means the build compiled, not that it has been fully tested.

## Current State

- All code is decompiled and builds for x64, but it is still being manually reviewed.
- I've playtested up to level 17 without any crashes, but they are bound to exist, especially in multiplayer/crossplatform.
- Mod support is partial and not ready for actual use.
- RexLiveless is supported.
- All assets are converted to common, readable formats:

| Asset type | Format |
| --- | --- |
| Textures | `.png` / `.dds` |
| Audio | `.wav` |
| Models, animations, skeletons, morph targets | `.glb` |
| Structured data | `.json` |
| List data | `.csv` |
| Fonts | `.ttf` |
| Movies | `.mp4` / `.wmv`|

## Setup

You need your own copy of the game. No game files are included.

1. Download and run the [Latest Release](https://github.com/SolarCookies/DeTiP/releases/latest)
2. When prompted, select your game `.iso` or the extracted folder containing the `.xex`.

## Building from Source

**Requirements:** CMake, Ninja, Vulkan SDK, Python, and LLVM/Clang

1. Run `Build.bat`.
2. Provide your game `.iso` in one of two ways:
   - Pass it to `Install.bat`.
   - Run the game and select it when prompted.
