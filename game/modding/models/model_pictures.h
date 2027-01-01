#pragma once

// The pictures of a mod's own model as textures of the game's (docs/native_fabric_models.md, 4): those inside its file, and
// where its fur is.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "game/modding/modding_pictures.h"

namespace detip::native::modding::models {

// The longest side of a picture on a model. One that is larger is made half as large until it is not: the game's own are a
// quarter of this, and the graphics card has every one of a garden's at once.
inline constexpr uint32_t kMostModelSide = 2048;

// Whether a picture is one of the game's by its own name ("aid_texture_...", or "aid_model_...#31" for one inside a model), and
// not a Texture asset. Its colours can't be had here, only shown.
bool IsGamePicture(std::string_view picture);
// A material's picture, of either sort, as the texture asset to show. Empty with *why.
std::string TextureNamed(std::string_view picture, std::string* why);

// A picture's colours times one of light's, as a glTF file has the colour of a material.
void Tint(Picture& picture, const std::array<float, 4>& colour);

// The png or jpeg inside a model's file as the texture asset `name`, its colours times `colour`; `what` is what the author
// calls it. `cutoff` is the alpha it is cut out at, none for what is solid all over. False with *why.
bool MakeModelPicture(const std::string& name, std::span<const uint8_t> file, const std::array<float, 4>& colour, std::optional<float> cutoff, std::string_view what, std::string* why);

// How solid something translucent is, 0 to 1. What is not said is what an insect's wing wants, or for a picture that has an
// alpha of its own, that.
struct Solidity {
  std::optional<double> whole;
  std::optional<double> marks;  // where the picture is another colour than most of it is
  std::optional<double> edge;   // at the rim of what the triangles have of the picture
};
// The picture of something translucent: its alpha is how solid it is. `corners` are the places of its triangles' corners in the
// picture, three for each. `shadow` is the name of another, whose alpha is where it stops the light. False with *why.
bool MakeSheerPicture(const std::string& name, const std::string& shadow, Picture picture, const std::array<float, 4>& colour, std::span<const std::array<float, 2>> corners, const Solidity& solidity, std::string* why);

// A plain texture asset of one colour. False with *why.
bool MakePlainPicture(const std::string& name, const std::array<float, 4>& colour, std::string* why);
// The Texture asset `mask`, white where there is no fur, as how long the fur is, white where it is longest. False with *why.
bool MakeFurFromBald(const std::string& name, std::string_view mask, std::string* why);

}  // namespace detip::native::modding::models
