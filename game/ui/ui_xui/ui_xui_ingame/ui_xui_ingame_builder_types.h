#pragma once

// ui_xui_ingame_builder, native: the two small scenes of the builder's file (stage 1 ui_xui_ingame_builder.cpp): the
// bouncer board's name tag and the house block counter. The grid cursor and the bouncer board's list are in
// ui_xui_ingame_border_types.h with the board.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// BouncerBoardNameTag (0x82150228, scene 83, 476 bytes): the name on the bouncer board's sign.
struct uiBouncerBoardNameTag_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle name;  // +472 its name label ("name_text")
};

// BuilderHouseblockCounter (0x821502C8, scene 47, 480 bytes): the house block counter.
struct uiBuilderHouseblockCounter_s {
  uiXuiScenePinata_s scene;
  uint32_t unknown_1D8;  // +472
  uiXuiHandle count;     // +476 its count label ("text")
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiBouncerBoardNameTag_s) == 476 && sizeof(uiBuilderHouseblockCounter_s) == 480);
#endif

}  // namespace detip::native::ui
