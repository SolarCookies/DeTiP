#pragma once

// ui_xui_ingame_live_datatransfer, native: the data transfer scenes shown while a live session moves data (stage 1
// ui_xui_ingame_live/ui_xui_ingame_live_datatransfer.cpp): DataTransfer (vtbl_DataTransfer 0x82155E40, scene 143, a
// plain pinata scene) and DataTransferLong (0x82155EE0, scene 144, 12772 bytes), which cycles loading tips.

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

inline constexpr uint32_t kDataTransferTips = 6;
inline constexpr uint32_t kDataTransferTipChars = 1024;  // 2048 bytes a tip

// DataTransferLong (12772 bytes): six random tips, the one showing, how long it has shown, and the text element the
// tips show in.
struct uiDataTransferLong_s {
  uiXuiScenePinata_s scene;
  char16_t tips[kDataTransferTips][kDataTransferTipChars];  // +472
  uint32_t tipIndex;                                        // +12760 -1 before the first shows
  float tipTimer;                                           // +12764
  uiXuiHandle tipsText;                                     // +12768
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiDataTransferLong_s) == 12772 && offsetof(uiDataTransferLong_s, tipIndex) == 12760);
#endif

}  // namespace detip::native::ui
