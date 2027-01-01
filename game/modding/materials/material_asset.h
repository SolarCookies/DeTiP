#pragma once

// The mods' materials as their files have them (docs/native_fabric_variants.md 16): what a model of the game's looks like
// while it wears one. The kind drawn is the old build's "TiP/ModelMaterial":
//
//   textures, game_textures   by the model's texture slot: a mod's Texture asset, or one of the game's textures
//   tint, tint_colour         the colour it is lit with where no light reaches
//   multiply, multiply_colour its colour multiplied by another
//   grayscale                 its colours drained toward grey, 0 to 1 (pinatas and what they wear)
//   coats                     paints and metals over its pictures, by texture slot (render/models/coat_look.h)
//
// A graph material ("TiP/Material") is read and refused with a line in the log.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "render/models/coat_look.h"

namespace detip::native::modding::materials {

struct Material {
  std::string path;
  std::vector<std::pair<std::string, std::string>> textures;       // a Texture asset by slot
  std::vector<std::pair<std::string, std::string>> game_textures;  // one of the game's by slot
  std::optional<uint32_t> tint;      // 0xRRGGBB
  std::optional<uint32_t> multiply;  // 0xRRGGBB
  float grayscale = 0.0f;
  std::vector<render::models::Coat> coats;
};

// The material of a file's type and values; `problems` gets what is wrong in it, which is then left out. None for a type that
// is not drawn, with the reason in `problems`.
std::optional<Material> ReadMaterial(std::string_view path, std::string_view type, const nlohmann::json& values, std::vector<std::string>& problems);

// A texture of the game's as a material names it.
struct GameTextureName {
  std::string asset;  // "aid_texture_...", or the model it is inside, "aid_model_..."
  std::string slot;   // of that model: a name, or "#2" for the second
};
// "pinata_misc_fogcubemap", "pinata_actor_animal_bear_default/BasicPaper.0" or "pinata_avatar_zzsignpost_main_default/#2".
GameTextureName GameTextureNameOf(std::string_view text);
// "#2" as 1; none for a slot by name.
std::optional<int32_t> SlotNumberOf(std::string_view slot);

}  // namespace detip::native::modding::materials
