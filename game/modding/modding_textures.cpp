#include "game/modding/modding_pictures.h"

#include <cstdint>
#include <format>
#include <map>
#include <optional>

#include "assets/asset_made.h"
#include "fabric/hash.h"
#include "fabric/names.h"

// GameTextureOf (modding_pictures.h), apart from the reading of pictures so that a check can have that without the game's
// assets.

namespace detip::native::modding {

namespace {

constexpr size_t kNameShown = 40;  // of a texture's own name in the game's, which has room for 86 in all

// The end of the path to read it by in a log, then a hash of the whole path, which case does not change.
std::string GameNameOf(const std::string& path) {
  const uint64_t hash = fabric::Hash64().Add(path).value();
  return std::format("aid_texture_mod_{}_{:016x}", path.substr(path.rfind('/') + 1).substr(0, kNameShown), hash);
}

}  // namespace

std::string GameTextureOf(std::string_view texture, std::string* why) {
  static std::map<std::string, std::string> made;  // the game's name by the lower case path; on the game's thread
  const std::string path = fabric::Lower(texture);
  if (const auto found = made.find(path); found != made.end()) {
    return found->second;
  }
  const std::optional<Picture> picture = ReadPictureOf(texture, why);
  const std::string name = GameNameOf(path);
  if (!picture || !assets::MakeTexture(name, picture->width, picture->height, picture->rgba, why)) {
    return {};
  }
  made.emplace(path, name);
  return name;
}

}  // namespace detip::native::modding
