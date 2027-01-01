#pragma once

// ui_xui_ingame_mateminigame, native: what the mini game hud calls that has no native version yet, besides the border
// files' pending header. Declared only, with the guest symbol or address each stands for.

#include <cstdint>

namespace detip::native::ui {

// uiGameGetImageFromTag(tag, image) (sub_825B4698): the aid of a tag's image. (As in entity_avatar_pinata_bag_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

}  // namespace detip::native::ui

namespace detip::native::video {

// Whether the display is wide (the word at 0x83A561F0). Read inline. (As in entity_scenecontrol_misc_pending.h.)
int32_t videoMainIsWideScreen();

}  // namespace detip::native::video
