#pragma once

// ui_xui_ingame_houseborder, native: HouseBorder (vtbl_HouseBorder 0x821533D8, scene 116, 596 bytes), the border of a
// house's inside scene (stage 1 ui_xui_ingame_houseborder.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"

namespace detip::native::ui {

// The block the house border is opened with: the house (null for a house only viewed), the stats tag of the house and
// whether the other cursor opened it.
struct uiHouseBorderInit_s {
  uint32_t unknown_00;
  Ptr<avatar::avatarInst_s> house;  // +4
  int32_t houseTag;                 // +8
  uint32_t otherCursor;             // +12
};

// HouseBorder: the house, its tag, the seconds left before the player is sent back, the cursor that opened it, and
// whether the return ran or waits for the border to sweep out.
struct uiHouseBorder_s {
  uiBorder_s border;
  Ptr<avatar::avatarInst_s> house;   // +572 null once it is gone
  int32_t houseTag;                  // +576
  float timeOut;                     // +580
  Ptr<cursor::cursorInst_s> cursor;  // +584 the cursor as the scene opened
  uint32_t returning;                // +588 ReturnToGarden ran
  uint32_t returnPending;            // +592 the return waits for the border to sweep out
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiHouseBorder_s) == 596 && offsetof(uiHouseBorder_s, timeOut) == 580 && offsetof(uiHouseBorder_s, returnPending) == 592);
#endif

}  // namespace detip::native::ui
