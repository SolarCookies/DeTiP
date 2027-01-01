// ui_xui_class_pinata_htmltext_ida, native: the html text's icon glyphs drawn: the callback the font asks for an icon
// glyph's size and texture. Retail 0x825BE4E0, never decompiled in stage 1
// game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_htmltext.cpp, so converted straight from the IDB.

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_htmltext_ida.h"

#include "core/native.h"
#include "game/db/db.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"

namespace detip::native::ui {

namespace {

}  // namespace

// uiTextIconGetTexture(context, glyph, a, width, height, flags, texture, uv): the glyph as big as the font is high (both
// sides, when asked), flag 1, the whole texture as its uv rectangle, and the texture of the glyph's icon in the icon
// list (none when it is not there), kept alive while the UI draws it. Always 0.
int32_t uiTextIconGetTexture(void* context, uint32_t glyph, uint32_t a, uint16_t* width, uint16_t* height, uint16_t* flags, void** texture, float* uv) {
  if (width != nullptr && height != nullptr) {
    uint32_t fontHeight = 0;
    uiXuiGetFontHeight(context, &fontHeight);
    const auto side = static_cast<uint16_t>(fontHeight);
    *width = side;
    *height = side;
  }
  *flags = 1;
  uv[0] = 0.0f;
  uv[1] = 0.0f;
  uv[2] = 1.0f;
  uv[3] = 1.0f;
  void* made = nullptr;
  const ds::dsList2_s* icons = uiTextIconListGet();
  const uint8_t* end = icons->top;
  for (const uint8_t* at = icons->base; at < end; at += sizeof(uiTextIcon_s)) {
    const auto* icon = reinterpret_cast<const uiTextIcon_s*>(at);
    if ((glyph & 0xFFFFu) == icon->glyph) {
      uiXuiCreateTexture(db::dbTextureGetCurrentFrameHeader(static_cast<db::dbTexture_s*>(icon->texture.get())), &made);
      break;
    }
  }
  *texture = made;
  if (made != nullptr) {
    uiXuiTextureAddRef(made);
  }
  return 0;
}
DETIP_NATIVE(sub_825BE4E0, uiTextIconGetTexture);

}  // namespace detip::native::ui
