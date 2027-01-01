#pragma once

#include <cstdint>

namespace detip::native::render::models {

// Which emissive textures of a model's draws are a glow (docs/native_deferred.md 11.24). The game uses an emissive texture
// for two things: a glow (a lantern's flame, lava, the Sherbat's pattern) and the self lighting of a character or the
// bluebell (its whole colour texture, or a plain white fill, added again so it never goes dark). The data does not tell
// them apart, so the avatar's draw says what the model is (game/scenegraph/scenegraph.h scenegraphDrawSetGlowRule).
enum class GlowRule : uint8_t {
  kAll,         // a prop, a home, the scenery: every emissive texture
  kPinata,      // a pinata: its glowing pattern or its own colours (the fire wings), not a plain fill
  kOwnPattern,  // a helper, a ruffian or a plant: a pattern of its own (a mask's, a chilli's), not its colour texture nor a fill
  kNever,       // a sour pinata: nothing
};

}  // namespace detip::native::render::models
