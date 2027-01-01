#pragma once

// anim table (from the IDB), native: the game's main, main_ReleaseNotOptBuild (retail 0x821C3D58; the source map puts
// it beside mainQuitToLauncher in stage 1 game/anim/anim_table.cpp, which never decompiled it, so it is converted
// straight from the IDB), the statics it owns, and what it calls that is not native yet.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/anim/anim_pending.h"
#include "platform/platform_win32.h"

namespace detip::native::gpu {

struct D3DDevice;

// The thread that owns the render device (the device's +0x2A88), set by whoever draws next. Read and written inline.
uint32_t* D3DDeviceGetOwnerThread(D3DDevice* device);

}  // namespace detip::native::gpu

namespace detip::native::render {

// The shader and vertex declaration tables made on the device (inlined in main): drawVertexShaderDx9Init (each entry
// of the vertex shader table at 0x82BF232C through meCreateVertexShader, sub_822083E0, once), drawVertexDeclaration
// Dx9Init (the declarations at 0x82BF2C48 through D3DDevice_CreateVertexDeclaration, sub_8265E940, once) and
// drawPixelShaderDx9Init (the pixel shader table at 0x82BF3E1C through meCreatePixelShader, sub_82205538). The native
// renderer makes its own pipelines from these tables.
void drawVertexShaderDx9Init();
void drawVertexDeclarationDx9Init();
void drawPixelShaderDx9Init();

}  // namespace detip::native::render

namespace detip::native::draw {

// drawGammaReset() (sub_822044C8): every gamma back to 1 and the ramp rebuilt.
void drawGammaReset();

}  // namespace detip::native::draw

namespace detip::native::video {

// videoMainBeginTiling(clearFlags) (sub_8229B080) and videoMainFinishTiling(a) (sub_8229B2A8): an empty frame begun and
// finished, so the targets exist before the first load.
void videoMainBeginTiling(uint32_t clearFlags);
void videoMainFinishTiling(uint32_t a);

// videoMainSetXDKScreenSaver(on) (sub_82B0A9A8): the console's screen saver turned on or off. (As in video_pending.h.)
void videoMainSetXDKScreenSaver(uint32_t on);

}  // namespace detip::native::video

namespace detip::native::game {

// gameAssetRefInit() (sub_82221358), as game/game/game.h declares it (game.h itself clashes with app_pending.h).
void gameAssetRefInit();

}  // namespace detip::native::game

namespace detip::native::hook {

// meInitSundry() (sub_824F0AF8): the tag class sort data sorted and the class names lowered, and the pinata marker
// executes set.
void meInitSundry();

}  // namespace detip::native::hook

namespace detip::native::fontcache {

struct CFontCache;
struct GlyphKey;
struct CachedChar;
struct Xui_FontCache_Renderer;

// CFontCache::UpdateCache(cache) (sub_82AD2000). (As in video_main_ida.h.)
void CFontCache__UpdateCache(CFontCache* cache);

// CFontCache::GetChar(cache, key) (sub_82AD0888) and PutInCache(cache, key) (sub_82AD1C80), as fontcache_pending.h
// declares them, and CFontCache::PeekChar(cache, key) (sub_82AD09E0): nonzero when key's glyph is drawn already.
CachedChar* CFontCache__GetChar(CFontCache* cache, const GlyphKey* key);
int32_t CFontCache__PeekChar(CFontCache* cache, const GlyphKey* key);

// The XUI font renderer over the font cache: operator new(4) with its vtable (0x82118EF8); null when out of memory.
Xui_FontCache_Renderer* fontcacheRendererNew();

}  // namespace detip::native::fontcache

namespace detip::native::ui {

// XuiFontSetRenderer(renderer) (sub_826E0100): the renderer XUI draws its text with.
void XuiFontSetRenderer(fontcache::Xui_FontCache_Renderer* renderer);

}  // namespace detip::native::ui

namespace detip::native::app {

// main_ReleaseNotOptBuild() (sub_821C3D58): the game's main. (As in app_pending.h.)
void main_ReleaseNotOptBuild();

// main's statics after the launch data (0x82C33D34): whether the launch data was read (+8), the boot started (+12, set
// before the pads are made) and whether the launch data came from the demo launcher (+20, 'CDL1' at its start).
// Native only: the guest keeps them at fixed addresses.
struct mainStatics_s {
  launchReturn_s launch;     // +0x00
  int32_t launchDataRead;    // +0x08
  int32_t bootStarted;       // +0x0C
  uint8_t unknown_10[4];     // +0x10
  int32_t demoMode;          // +0x14
};
mainStatics_s* mainGetStatics();

// The launch data (as anim_pending.h declares it) and the demo launcher's flag (as app_pending.h declares it).
launchReturn_s* appGetLaunchReturn();
int32_t appMainGetDemoMode();

// Whether the boot movies may be skipped with the pad (0x83D268A4), set once the boot has loaded the front end; read by
// mePlayVideo (sub_821C49B0).
int32_t* appBootGetMovieSkipAllowed();

}  // namespace detip::native::app
