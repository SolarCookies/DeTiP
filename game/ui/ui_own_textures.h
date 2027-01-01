#pragma once

// The program's own pictures on the game's menus (native only): the files of data/ui made into textures the game opens by
// name like its own (assets/asset_made.h).

namespace detip::native::ui {

// The monitor on the pause ring's Quit to Desktop leaf.
inline constexpr const char* kQuitToDesktopIcon = "aid_texture_detip_quit_to_desktop";

// Makes them, once at the start, before modding::Start ends the making.
void uiMakeOwnTextures();

}  // namespace detip::native::ui
