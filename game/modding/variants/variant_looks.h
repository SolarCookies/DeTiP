#pragma once

// The look a pinata is drawn in (docs/native_fabric_variants.md 4.6): made from a mod's pattern and palette, shared by
// every pinata that wears it, and set round the avatar's draw (game/avatar/avatar_draw.cpp). Only the picture is changed:
// nothing here reaches the simulation.

#include <cstdint>
#include <memory>
#include <optional>

#include "game/modding/materials/materials.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_look_maker.h"
#include "render/models/pattern_look.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// The look of a loaded requirement, its pattern in its palette, made at the first ask and kept for the rest of the run; none
// when its pattern or its palette is not loaded. Its pictures are read on a worker, so a pinata wears its own colours until
// they are there. Any thread.
std::shared_ptr<const MadeLook> LookOf(const Requirement& requirement);

// One of the mods' looks as a pinata has it; without a requirement it has its own colours.
struct ShownLook {
  const Requirement* requirement = nullptr;
  float share = 0.0f;  // how far it is drawn in
};

// What a mod gives in the place of one of the game's looks of a species, the last loaded; null for none.
const Requirement* ReplacedLookOf(int32_t species, Replaces which);
// The mods' look a pinata has at this moment, its custom variant or what replaces the game's look it has, or the one it
// stands for (variant_standins.h); null for the game's own colours. Looks that blend into each other count from half way.
const Requirement* RequirementShownBy(const avatar::avatarInst_s* inst);
// The same with how far it is drawn in, from the moment it starts to come in.
ShownLook LookShownBy(const avatar::avatarInst_s* inst);

// The materials the variants wear, opened at the first call that has the renderer, so that a draw finds them. The game's thread.
void OpenLookMaterials();

// The avatar's model, drawn from here to the end of the scope, is drawn in the avatar's look: in a pattern's colours, or in the
// material of a variant that has one.
class DrawnLook {
 public:
  DrawnLook(const avatar::avatarInst_s* inst, int32_t tag, scenegraph::scenegraphInst_s* model);
  ~DrawnLook();
  DrawnLook(const DrawnLook&) = delete;
  DrawnLook& operator=(const DrawnLook&) = delete;

 private:
  std::optional<materials::DressedModel> material_;
};

}  // namespace detip::native::modding::variants
