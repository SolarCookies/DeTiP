# DeTiP: Viva Piñata: Trouble in Paradise Decompiled

A decompilation of *Viva Piñata: Trouble in Paradise* (Xbox 360) that runs natively on x64 with fully reconstructed source code that is readable.

> [!CAUTION]
> DeTiP is only partially playable, and **it's not recommended to play it yet**. Expect bugs, missing logic, and possible crashes, especially in multiplayer and cross-platform play. It's only been playtested up to level 17.
>
> If you do play and find a crash, please [submit an issue](https://github.com/SolarCookies/DeTiP/issues) and I'll look into it.



## AI Use

Unlike [ReTiP](https://github.com/SolarCookies/TiP-Recomp), this project uses AI on the code side to speed things up, most of the work is analysis and in general does not involve any creativity. I did 6% by hand in a year for the recomp, at that speed it would take me around 16 years. So rather then devote that much of my time to this project I utilized AI, All art and sounds in the decomp thats not in the base game is made by artists I've commissioned.

I understand if you don't want to play it because of the AI use on the code end, which is why the two projects have separate repos. ReTiP will stay AI free and will be archived for anyone to fork and continue.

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
