#include "game/ui/ui_own_textures.h"

#include <optional>
#include <string>

#include "assets/asset_made.h"
#include "game/modding/modding_pictures.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::ui {

void uiMakeOwnTextures() {
  std::string why;
  const std::optional<modding::Picture> icon = modding::ReadPicture(platform::ShippedFolder() / "data" / "ui" / "quit_to_desktop.png", &why);
  if (!icon || !assets::MakeTexture(kQuitToDesktopIcon, icon->width, icon->height, icon->rgba, &why)) {
    platform::LogWarn("ui: {} could not be made, so its leaf has no picture: {}", kQuitToDesktopIcon, why);
  }
}

}  // namespace detip::native::ui
