#pragma once

// ui_xui_ingame_bag_display, native: BagDisplay (vtbl_BagDisplay 0x8214FAD0, scene 8, 756 bytes), the bag of seeds and
// items over the cursor (stage 1 ui_xui_ingame_bag_display.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::avatar {
struct avatarInst_s;  // an object in the world (game/avatar)
}  // namespace detip::native::avatar

namespace detip::native::ui {

struct uiXuiScrollyList_s;  // the scrolly list (ui_xui_class_pinata_views_types.h)

// The block the bag display is opened with: the bag and the item the list starts on (0 for the first).
struct uiBagDisplayInit_s {
  Ptr<avatar::avatarInst_s> bag;  // +0
  uint32_t start;                 // +4
};

// The bag display's cached ui params (its scene's "aid_misc_pinata_ui_params_cached_" resource,
// aid_misc_pinata_ui_params_cached_ingamebagdisplay), the data assetManOpen gives for it (docs/native_install.md 10.4,
// Misc as native records): the seconds an error text holds, the json's errorHoldSeconds.
struct uiBagDisplayUiParams_s {
  float errorHoldSeconds;
};

inline constexpr uint32_t kBagDisplayErrorKeyChars = 256;

// BagDisplay: its error text (the text grows in toward the target scale at 6 a second and holds), its bag and its
// scrolly list, whether the list's buttons show, and the error's loc text key.
struct uiBagDisplay_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle errorText;                       // +472 "errorText"
  uiXuiHandle errorLabel;                      // +476 "errorTextText"
  Ptr<avatar::avatarInst_s> bag;               // +480
  Ptr<uiXuiScrollyList_s> list;                // +484 the nested scrolly list (scene 98)
  uint32_t showButtons;                        // +488 the list's buttons may show
  float targetScale;                           // +492 the error text's target scale
  char errorKey[kBagDisplayErrorKeyChars];     // +496 the shown error's loc text key
  float errorHold;                             // +752 the seconds the error still holds
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiBagDisplay_s) == 756 && offsetof(uiBagDisplay_s, targetScale) == 492 && offsetof(uiBagDisplay_s, errorHold) == 752);
#endif

}  // namespace detip::native::ui
