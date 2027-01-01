#pragma once

// A mod's coat on a model (docs/native_fabric_variants.md 16.3): a paint or a metal over the model's own pictures, which keeps
// their light and dark so what is on them stays readable. The game's side makes it from a material asset and gives it to the
// model it draws (game/scenegraph/scenegraph.h scenegraphDrawSetCoats).

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "render/render_types.h"

namespace detip::native::render::models {

// Which of the parts a coat names it covers: all of them, or only a pinata's hide, which is its fur and what turns grey on a wild
// one. The game keeps a wild pinata's eyes, mouth and tongue in their colours, so its own shaders tell the two apart.
enum class CoatParts : uint8_t { kAll, kHide };

// One coat, over the parts of the model whose colour texture it names. In a name '*' stands for any letters, and case does not
// matter.
struct Coat {
  std::vector<std::string> slots;   // the textures it covers; empty for the whole model
  std::vector<std::string> except;  // and the ones it leaves alone
  CoatParts parts = CoatParts::kAll;
  std::array<float, 3> colour = {1.0f, 1.0f, 1.0f};
  float bare = 1.0f;     // how much of it covers a fur where it has no length: a pinata's eyes, mouth and beak, 0 to 1
  float picture = 0.0f;  // how much of the model's own colours shows through, 0 to 1
  float relief = 1.0f;   // and of their light and dark, 0 to 1: less for one solid colour over a patterned fur
  float metal = 0.0f;    // how much it mirrors what is round it in its own colour, 0 to 1
  float shine = 0.0f;    // how bright the light's highlight on it is, 0 to 1
  float hold = 0.8f;     // how far it keeps its colour in the night, which takes that of everything else, 0 to 1
  std::array<float, 3> glow = {};

  bool glows() const { return glow[0] > 0.0f || glow[1] > 0.0f || glow[2] > 0.0f; }
};

// A model's coats, the first one that covers a part being the one it wears. Made once and never changed: the render thread
// reads it while the game draws the next frame.
struct CoatLook {
  std::vector<Coat> coats;
  TextureId chrome;  // the cube the metal mirrors where no ray traces it
};

using WornCoats = std::shared_ptr<const CoatLook>;  // null for a model without one

}  // namespace detip::native::render::models
