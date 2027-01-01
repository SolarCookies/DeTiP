#pragma once

// ui_xui_ingame_shop_requirements, native: the struct of ShopRequirements (scene 87, stage 1
// ui_xui_ingame_shop/ui_xui_ingame_shop_requirements.cpp), the requirements screen of a shop item or a challenge.
// Offsets in the comments are the guest's.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

struct JournalCursor_s;    // a journal cursor (ui_xui_ingame_journal_types.h)
struct uiXuiReqsList_s;    // the requirements list (XuiClassPinataReqsList_c, ui_xui_class_pinata_lists_types.h)

// The block the screen is opened with: a challenge's (nonzero +0: its kind at +8, 1 none, 2 a world challenge, 3 a
// tutorial; the challenge's index at +12 into the block at +16, whether all are finished at +20) or a shop's (+4).
struct uiShopRequirementsInit_s {
  int32_t challenge;        // +0
  uint32_t shop;            // +4
  int32_t kind;             // +8
  uint32_t index;           // +12
  Ptr<const void> data;     // +16 the world challenges (80 bytes each) or the tutorials
  uint32_t finishedAll;     // +20
};

// ShopRequirements (492 bytes): whether the screen is the other player's (the pinata scene's +468), the cursor's element
// and cursor, whether the cursor waits to be shown at its first target, the head's texture and the requirements list.
struct uiShopRequirements_s {
  uiXuiScenePinata_s scene;            // its localPlayer (+468) is set for the other player's screen
  uiXuiHandle cursorElement;           // +472 "button_Cursor"
  Ptr<JournalCursor_s> cursor;         // +476
  int32_t cursorHidden;                // +480
  Ptr<const void> headTexture;         // +484
  Ptr<uiXuiReqsList_s> reqs;           // +488
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiShopRequirements_s) == 492 && offsetof(uiShopRequirements_s, reqs) == 488 && offsetof(uiShopRequirementsInit_s, finishedAll) == 20);
#endif

}  // namespace detip::native::ui
