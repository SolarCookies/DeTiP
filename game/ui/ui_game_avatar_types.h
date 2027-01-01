#pragma once

// ui_game_avatar, native: the avatar ui's params record (docs/native_install.md 10.4, Misc as native records), apart
// from ui_game_types.h so the misc loader can fill it without the ui's other headers.

#include <cstdint>

namespace detip::native::ui {

// uiGameAvatarParams_s: the uiAvatarParams asset (aid_misc_pinata_ui_params_avatar), the data assetManOpen gives for
// it, the json's renameCheer: the cheer a rename gives.
struct uiGameAvatarParams_s {
  float renameCheer;
};

}  // namespace detip::native::ui
