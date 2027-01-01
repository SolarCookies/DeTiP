#pragma once

// ui_xui_ingame_shop_messagebox, native: the structs of ShopMessageBox (scene 37, stage 1
// ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox.cpp), the shop's message box (a speech bubble the shop keeper talks
// in), and of the store's confirm sale box (scene 73) built the same way. Offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// ShopMessageBox (484 bytes): its speech bubble, whether the box is wanted on screen, and whether it has been shown once.
struct uiShopMessageBox_s {
  uiXuiScenePinata_s scene;
  Ptr<uiXuiSpeechBubble_s> bubble;  // +472 the "textBox" child's
  int32_t wanted;                   // +476
  int32_t open;                     // +480
};

// StoreConfirmSale (484 bytes): a message box of its own scene.
using uiStoreConfirmSale_s = uiShopMessageBox_s;

// The block the confirm sale box is opened with: the text to confirm at +24.
struct uiStoreConfirmSaleInit_s {
  uint32_t unknown_00[6];
  Ptr<const char16_t> text;  // +24
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiShopMessageBox_s) == 484 && offsetof(uiShopMessageBox_s, open) == 480 && offsetof(uiStoreConfirmSaleInit_s, text) == 24);
#endif

}  // namespace detip::native::ui
