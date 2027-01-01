// settings font, native only: the game's font as an ImGui font (settings_font.h).

#include "game/settings/settings_font.h"

#include <cstdio>

#include <imgui.h>

#include "assets/assets.h"
#include "game/asset/asset_pending.h"
#include "game/fontcache/fontcache_files_types.h"
#include "platform/platform_log.h"

namespace detip::native::settings {

namespace {

constexpr const char* kFontAsset = "aid_fontcachesbm_pinata_english";

}  // namespace

ImFont* settingsFontAdd(ImFontAtlas* atlas, float size) {
  // Opened once and kept open: the atlas reads the font's bytes for as long as it lives.
  static const auto* font = static_cast<const fontcache::fontcacheSbmFile_s*>(assets::AssetGetData(assets::OpenNamed(kFontAsset)));
  if (font == nullptr || font->font.empty()) {
    platform::LogWarn("settings: the game's font ({}) is not installed; the screens use ImGui's own", kFontAsset);
    return nullptr;
  }
  ImFontConfig config;
  config.FontDataOwnedByAtlas = false;
  std::snprintf(config.Name, sizeof(config.Name), "Viva Pinata (the game's)");
  return atlas->AddFontFromMemoryTTF(const_cast<uint8_t*>(font->font.data()), static_cast<int>(font->font.size()), size, &config);
}

}  // namespace detip::native::settings
