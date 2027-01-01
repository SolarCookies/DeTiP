#pragma once

// ui_xui_ingame_mateminigameborder, native: MateMiniGameBorder (vtbl_MateMiniGameBorder 0x821565C0, scene 115, 584
// bytes), the border around the mating mini game (stage 1 ui_xui_ingame_mateminigameborder.cpp).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"

namespace detip::native::ui {

struct uiMateMiniGameBorder_s {
  uiBorder_s border;
  uint32_t exiting;         // +572 the border is on its way out
  uint32_t showGardenName;  // +576 the garden's name border shows once it is done
  uint32_t finished;        // +580
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiMateMiniGameBorder_s) == 584);
#endif

}  // namespace detip::native::ui
