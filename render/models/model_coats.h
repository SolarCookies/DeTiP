#pragma once

// What a draw of a model in a mod's coat (coat_look.h) binds for it: the cube its metal mirrors, in the environment's slot, and
// the coat in a uniform block of its own (shaders/render_model_coat.hlsli). It touches neither the mesh nor the draw's textures,
// so a coated model shares both with every other model of its kind.

#include <optional>

#include "render/models/coat_look.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render::frame {
struct FrameContext;
}

namespace detip::native::render::models {

struct ModelDraw;
struct PixelMaterial;

// CoatConstants in shaders/render_model_coat.hlsli, row for row, at fragment uniform slot 1.
struct CoatConstants {
  float colour[4] = {};  // rgb its colour, w how much of the model's own colours shows through
  float look[4] = {};    // x the metal, y the shine, z one over the brightness the model's picture has on average with what raises it, w how much covers a fur's bare parts
  float glow[4] = {};    // rgb what it glows, w the alpha it writes, which tells the night to leave it its colour (0 for the draw's own)
  float more[4] = {};    // x how much of the picture's light and dark shows, y what raises a dark picture, the rest unused

  friend bool operator==(const CoatConstants&, const CoatConstants&) = default;
};

// Whether a part drawn with this shader is a pinata's hide (CoatParts::kHide). `greys` is whether any part of its model turns
// grey: the sours and the choclodocus have none that does. Theirs is what has velvet or takes on a sick pinata's colours, but for
// their mouths, the only parts of them with a normal map.
bool IsHide(const PixelMaterial& material, bool greys);

// The coat a part wears whose colour texture has this name, null for a part without one; null when it wears none.
const Coat* CoatOver(const CoatLook& look, const char* texture_name, bool hide);

// The colour a coated part has on the whole, for what reads a surface as one colour (the ray traced bounce and reflections):
// `own` the model's, by its vertex colours.
std::array<float, 3> CoatSurface(const Coat& coat, const std::array<float, 3>& own);

// The cube the draw's coat mirrors; none for a coat that is no metal.
std::optional<TextureBinding> BindCoatChrome(const frame::FrameContext& context, const ModelDraw& draw, const CoatLook& look);

// The draw's constants. `mirrors`: its cube is bound, or its reflections are traced.
CoatConstants CoatConstantsOf(const frame::FrameContext& context, const ModelDraw& draw, bool mirrors);

// Whether the frame has a coat that keeps its colour at night (Coat::hold), drawn before this in the scene itself. The night's
// darkness comes over the finished picture (shaders/render_post_dof.hlsl), so the coat leaves how far it holds in the scene's
// alpha, in fifteenths above kHeldAlpha, which only such a frame is read by.
bool FrameHoldsColours(const frame::FrameContext& context);
inline constexpr int kHeldAlpha = 224;
inline constexpr int kHeldSteps = 15;

}  // namespace detip::native::render::models
