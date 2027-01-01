#pragma once

// The looks the renderer draws (render/models/pattern_look.h), made of a requirement's pattern and palette
// (docs/native_fabric_variants.md 4), and the changing one of a single pinata, whose palette's graph recolours it
// (variant_palettes.h). Its pictures are read on the renderer's worker.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/modding/variants/variant_assets.h"
#include "render/models/pattern_look.h"
#include "render/textures/pattern_pictures.h"

namespace detip::native::render {
class Renderer;
}

namespace detip::native::modding::variants {

// What the small pictures of a slot are made of. Only the renderer's worker reads them, after the slot's own pictures.
struct SlotSources {
  std::shared_ptr<const render::PartPicture> parts;
  std::shared_ptr<const render::MapPicture> maps;  // null for a slot without a glow
  bool glow_coloured = false;
};

// A look and what it is made of.
struct MadeLook {
  render::models::PatternLook look;
  std::vector<uint8_t> greys;                         // the parts its pictures have, ascending
  std::vector<SlotSources> sources;                   // of each of the look's pictures
  std::vector<std::shared_ptr<const void>> textures;  // its pictures on the graphics card, let go with it
};

// The cube the game's own shiny things reflect, for what a mod makes of metal.
render::TextureId ChromeCube(render::Renderer& renderer);

// The look of a loaded requirement; none when its pattern or its palette is not loaded. Any thread.
std::shared_ptr<const MadeLook> MakeLook(render::Renderer& renderer, const VariantAssets& assets, const Requirement& requirement);

// A copy of a look for one pinata, in colours and amounts that change. Its parts, face, glow and metal are the look's own;
// the two small pictures the lights and the bounce read are its own. The game's thread.
class ChangingLook {
 public:
  // `name` for the log.
  ChangingLook(render::Renderer& renderer, std::shared_ptr<const MadeLook> of, const std::string& name);

  // The look in these colours by grey, its glow and its metal this strong, or as strong as its pattern has them.
  std::shared_ptr<const render::models::PatternLook> In(const std::map<uint8_t, uint32_t>& colours, std::optional<float> glow, std::optional<float> metal);
  // The small pictures made again in the last colours In was given: slower, and not for every frame.
  void RefreshPictures();

 private:
  struct Pictures;
  std::shared_ptr<const MadeLook> of_;
  std::shared_ptr<Pictures> pictures_;  // shared with the looks In gave, which the render thread may still draw
};

}  // namespace detip::native::modding::variants
