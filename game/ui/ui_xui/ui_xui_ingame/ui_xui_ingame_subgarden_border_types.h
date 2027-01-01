#pragma once

// ui_xui_ingame_subgarden_border, native: SubGardenBorder (vtbl_SubGardenBorder 0x82159E70, scene 117, 600 bytes), the
// border scene of the sub gardens, and the arctic, desert and main ones on the same struct (stage 1
// ui_xui_ingame_subgarden_border*.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"

namespace detip::native::generator2 {
struct generator2Generator_s;  // the garden's generator (game/generator2)
}  // namespace detip::native::generator2

namespace detip::native::ui {

// The block a sub garden border is opened with: the sub garden's script and the scene thread it is pushed on (0 on the
// way back to the main garden).
struct uiSubGardenBorderInit_s {
  uint8_t scriptAid[8];  // +0
  int32_t threadId;      // +8
};

struct uiSubGardenBorder_s {
  uiBorder_s border;
  uint32_t unknown_23C;                                 // +572
  uint8_t scriptAid[8];                                 // +576
  int32_t threadId;                                     // +584 appSceneId_e, 0 on the way out
  int32_t finishCountdown;                              // +588 ticks left before the border may finish
  Ptr<generator2::generator2Generator_s> generator;     // +592 the garden's generator, found on the first check
  uint32_t unknown_254;                                 // +596
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiSubGardenBorder_s) == 600 && offsetof(uiSubGardenBorder_s, scriptAid) == 576 && offsetof(uiSubGardenBorder_s, generator) == 592);
#endif

}  // namespace detip::native::ui
