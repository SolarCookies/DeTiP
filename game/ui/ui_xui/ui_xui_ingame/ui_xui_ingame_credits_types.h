#pragma once

// ui_xui_ingame_credits, native: Credits (vtbl_Credits 0x82152A50, scene 123, 508 bytes), the chocolate coin counter
// that counts the number shown towards the player's coins in the local or the couch player's panel (stage 1
// ui_xui_ingame_credits.cpp). Offsets in the comments are the guest's.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// The pinata scene's +0x1D4 (localPlayer) is the user the ui game showed the credits for; a non zero user moves the
// scene to the right edge and shows the couch panel.
struct uiCredits_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle localText;   // +472 the local panel's "text_Credits"
  uiXuiHandle couchText;   // +476 the couch panel's "text_Credits"
  uiXuiHandle localPanel;  // +480 "local"
  uiXuiHandle couchPanel;  // +484 "couch"
  uint32_t credits;        // +488 the number shown, -1 before the first
  uint32_t wanted;         // +492 the number counted towards
  float closeTimer;        // +496 seconds left before the scene hides
  uint32_t shown;          // +500 the ui game holds the scene open (uiGameShowCredits)
  uint32_t saving;         // +504 the saving notice keeps it open (uiGameSetCreditsSaving)
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCredits_s) == 508);
#endif

}  // namespace detip::native::ui
