#pragma once

// video, native: the video settings (stage 1 game/video), as the fields the decompiled code reads lay them out.

#include <cstdint>

#include "platform/platform_win32.h"  // platform::VideoMode_s


namespace detip::native::video {

// videoParams_s: the video params videoMainInit fills and meVideoInit makes the device from (0x83A56158, the
// workspace's +176).
struct videoParams_s {
  uint32_t tiling;           // +0x00 2 when the frame is tiled
  uint32_t width;            // +0x04 the back buffer's width, 1280
  uint32_t height;           // +0x08 its height, 720
  uint32_t unknown_0C;       // +0x0C
  uint32_t unknown_10;       // +0x10 0x200000
  uint32_t unknown_14;       // +0x14 0x8000
  uint32_t unknown_18;       // +0x18 1
  uint8_t unknown_1C;        // +0x1C 2
  uint8_t tilingMode;        // +0x1D 1 two tiles, 2 four
  uint8_t unknown_1E;        // +0x1E 1
  uint8_t wideScreen;        // +0x1F the presentation interval is immediate when set (meCreatePresentParams)
  uint8_t deviceUnset;       // +0x20 set when no device override is given; the wider vertical safe area
  uint8_t unknown_21;        // +0x21 1
  uint8_t unknown_22[2];     // +0x22
};
static_assert(sizeof(videoParams_s) == 0x24);

// The safe area videoSafeAreaUpdateFromParams computes (the workspace's +248 to +327).
struct videoSafeArea_s {
  float titleWidth;     // +0x00
  float titleHeight;    // +0x04
  float actionWidth;    // +0x08
  float actionHeight;   // +0x0C
  float safeWidth;      // +0x10 the smaller of each
  float safeHeight;     // +0x14
  float marginY;        // +0x18
  float marginX;        // +0x1C
  float farY;           // +0x20
  float farX;           // +0x24
  float bottom;         // +0x28
  float right;          // +0x2C
  float innerWidth;     // +0x30
  float innerHeight;    // +0x34
  float outerTop;       // +0x38
  float outerLeft;      // +0x3C
  float outerBottom;    // +0x40
  float outerRight;     // +0x44
  float bottom2;        // +0x48
  float right2;         // +0x4C
};
static_assert(sizeof(videoSafeArea_s) == 0x50);

// One EDRAM tile of a tiled frame, in pixels (meVideoInit; D3DDevice_BeginTiling's rectangles).
struct videoTileRect_s {
  uint32_t left;    // +0x00
  uint32_t top;     // +0x04
  uint32_t right;   // +0x08
  uint32_t bottom;  // +0x0C
};
static_assert(sizeof(videoTileRect_s) == 0x10);

// The most tiles a frame is split into (four with tiling mode 2).
inline constexpr uint32_t kVideoMaxTiles = 4;

// videoMainWorkspace_s (name proposed): the render globals at 0x83A560A8, by the fields the code reads.
struct videoMainWorkspace_s {
  uint32_t surfaces[7];              // +0x000 the two front buffers, the main colour surface and the one after it, the post colour, main depth and post depth surfaces: Direct3D resources on the guest, the renderer's named targets natively, so never set
  uint32_t frontBufferIndex;         // +0x01C the front buffer shown, 0 after meVideoInit
  videoTileRect_s tiles[kVideoMaxTiles];  // +0x020 the frame's tiles, meVideoInit; natively the frame is one target and nothing reads them
  uint8_t unknown_060[0x40];         // +0x060
  uint32_t tiledWidth;               // +0x0A0 the main surfaces' size: the widest tile and the height, each rounded up to 32
  uint32_t tiledHeight;              // +0x0A4
  int32_t initialising;      // +0x0A8 set while the screen saver is told
  uint8_t clearColour[4];    // +0x0AC the frame's clear colour as A, R, G, B (videoMainBeginTiling)
  videoParams_s params;      // +0x0B0
  int32_t resetPending;      // +0x0D4 nonzero while new settings wait to be applied
  uint8_t unknown_0D8[4];    // +0x0D8
  int32_t reversedDepth;     // +0x0DC the depth range runs 1 to 0 (meSetViewport), the floating point depth buffer's
  uint8_t unknown_0E0[4];    // +0x0E0
  int32_t frontBufferUsers;  // +0x0E4 the loading screen's users: above 0 while it is drawn and nothing else may show
  uint32_t loadingScreenLastTick;  // +0x0E8 the tick count the loading screen was last drawn at
  uint32_t unknown_0EC;      // +0x0EC cleared with the last tick by the front buffer's first user
  uint32_t modeFlags[2];     // +0x0F0 50 Hz when the first is set and the second clear
  videoSafeArea_s safeArea;  // +0x0F8
  int32_t wideScreen;        // +0x148
};
static_assert(sizeof(videoMainWorkspace_s) == 0x14C);

// XVIDEO_MODE, what XGetVideoMode fills: the platform layer's.
using videoMode_s = platform::VideoMode_s;

// D3DPRESENT_PARAMETERS as the game fills it (124 bytes), by word.
struct videoPresentParams_s {
  uint32_t words[31];
};
static_assert(sizeof(videoPresentParams_s) == 124);

}  // namespace detip::native::video
