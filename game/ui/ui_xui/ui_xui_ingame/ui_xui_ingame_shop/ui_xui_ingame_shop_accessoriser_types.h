#pragma once

// ui_xui_ingame_shop_accessoriser, native: the structs of the accessory shop (stage 1
// ui_xui_ingame_shop/ui_xui_ingame_shop_accessoriser.cpp): ShopAccessoriser (scene 36). Offsets in the comments are the
// guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ui {

// AccessoryAvatarViewer, the shop's avatar viewer (ui_xui_class_pinata_views_types.h, beside the viewer it extends).
struct uiAccessoryAvatarViewer_s;

// The block the shop is opened with: the shop's object (its tag at +132 is what the viewer shows).
struct uiShopAccessoriserInit_s {
  Ptr<avatar::avatarInst_s> object;
};

// ShopAccessoriser (492 bytes): the avatar viewer, a word set to -1, the accessory of the viewer's own that the one
// tried on stands in for (1 for none) and its position (14 for none), and the "counter" text (which also flashes the
// shop's errors).
struct uiShopAccessoriser_s {
  uiXuiScenePinata_s scene;
  Ptr<uiAccessoryAvatarViewer_s> viewer;  // +472
  int32_t unknown_1DC;                    // +476
  int32_t soldTag;                        // +480
  int32_t soldPos;                        // +484
  uiXuiHandle counter;                    // +488
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiShopAccessoriser_s) == 492 && offsetof(uiShopAccessoriser_s, soldTag) == 480 && offsetof(uiShopAccessoriser_s, counter) == 488);
#endif

}  // namespace detip::native::ui
