#pragma once

// game_profile, native: what the game profile calls that has no native version yet. Declared only, with the guest
// symbol or address each stands for; declarations other pending headers already have are repeated word for word.

#include <cstdint>

namespace detip::native::game {

// meGameProfileSetMode(mode) (sub_824DA050, native in game/ui/ui_game.cpp): the profile's mode left and the new one
// entered. Repeated from ui_game.h, which can not be included beside the profile's own types (ui_game_pending.h has a
// copy of the workspace).
void meGameProfileSetMode(uint32_t mode);

}  // namespace detip::native::game

namespace detip::native::ui {

// uiGameShowSaving(owner) (sub_825B4118) and uiGameCloseSaving(handle) (sub_825B4170), native in game/ui/ui_game.cpp:
// the saving scene shown, its handle; and closed. Repeated from ui_game.h for the same reason.
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);

}  // namespace detip::native::ui

namespace detip::native::support {

// The content record's words past its slot (0x82BA4C30): the value to open, a device for a photo (+60), which a loaded
// profile sets to its own device. Read and written inline. (As in cursor_tool_bag_pending.h.)
uint32_t& supportPinataSaveGameContentOpenValue();

}  // namespace detip::native::support
