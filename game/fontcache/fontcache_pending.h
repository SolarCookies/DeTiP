#pragma once

// fontcache, native: what the native font cache code calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native.
//
// The font cache library is native (fontcache_library.h). Left here is the font renderer's way of drawing through XUI's
// device (DrawCharsToDevice): the native UI draws its text itself (ui/ui_text.cpp), so nothing natively calls it.

#include <cstdint>

#include "game/fontcache/fontcache_library.h"
#include "platform/platform_win32.h"

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

struct renderTexture_s;  // a texture (the guest's D3DTexture)

// The render device (*0x83DBD520) and the device override (*0x83DBD524), null when none. Read inline.
gpu::D3DDevice* renderGetDevice();

// An XUI render source's texture (its +200 virtual, then the result's +8 virtual), null when it has none, and a
// reference taken on a texture (its count at +60 raised).
renderTexture_s* renderXuiSourceGetTexture(void* source);
void renderTextureAddRef(renderTexture_s* texture);

}  // namespace detip::native::render

namespace detip::native::fontcache {

// fontDrawChars(device, font, chars, count, texture, flags) (sub_82210B28): the characters drawn.
uint32_t fontDrawChars(gpu::D3DDevice* device, void* font, const char16_t* chars, uint32_t count, render::renderTexture_s* texture, uint32_t flags);

}  // namespace detip::native::fontcache

