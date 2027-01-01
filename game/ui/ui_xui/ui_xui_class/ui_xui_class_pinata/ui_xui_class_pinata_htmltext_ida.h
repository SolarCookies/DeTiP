#pragma once

// ui xui class pinata html text (from the IDB), native (stage 2): uiTextIconGetTexture (retail 0x825BE4E0, never
// decompiled in stage 1 game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_htmltext.cpp, converted
// straight from the IDB), and the UI service calls it makes.

#include <cstdint>

#include "render/render_types.h"

namespace detip::native::ui {

int32_t uiTextIconGetTexture(void* context, uint32_t glyph, uint32_t a, uint16_t* width, uint16_t* height, uint16_t* flags, void** texture, float* uv);

// Pending: XuiGetFontHeight(context, height) (sub_826DFC30): the height of the font drawing the glyph;
// XuiCreateXuiTexture9(device, header, texture) (sub_826E6468): a UI texture over a game texture (the XUI system's
// device is the UI's own here). The texture is then kept alive while the UI draws it (uiXuiTextureAddRef, as in
// ui_xui_pending.h; the original calls the texture's third method and gives its result a reference).
void uiXuiGetFontHeight(void* context, uint32_t* height);
void uiXuiCreateTexture(render::TextureRef header, void** texture);
void uiXuiTextureAddRef(void* texture);

}  // namespace detip::native::ui
