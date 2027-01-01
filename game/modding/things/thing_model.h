#pragma once

// A thing's own copy of the game's model it has, with other pictures on it (docs/native_fabric_pinatas.md 4.2, level A).
// The model stays the installed binary glTF; only the textures its scene graph names are others.

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::modding::things {

// The model's texture slots ("Worm_Main_Xenon"), in its order. Empty with *why for a file that is no model of the game's.
std::vector<std::string> TextureSlotsOf(std::span<const uint8_t> model, std::string* why);

// The model with the texture assets given for slots in place of its own, for the asset called `name`. Empty with *why.
std::vector<uint8_t> WithTextures(std::span<const uint8_t> model, std::string_view name, const std::map<std::string, std::string>& textures, std::string* why);

}  // namespace detip::native::modding::things
