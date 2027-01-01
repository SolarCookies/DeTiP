#pragma once

// ui_xui_ingame_creditsborder, native: CreditsBorder (vtbl_CreditsBorder 0x82152B18, scene 142, 580 bytes), the border
// around the credits script scene (stage 1 ui_xui_ingame_creditsborder.cpp).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"

namespace detip::native::ui {

struct uiCreditsBorder_s {
  uiBorder_s border;
  uint32_t exiting;          // +572 the credits are done, the front end comes next
  uiXuiHandle dummyButton;   // +576 "dummyButton", enabled once the loading is done
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCreditsBorder_s) == 580);
#endif

}  // namespace detip::native::ui
