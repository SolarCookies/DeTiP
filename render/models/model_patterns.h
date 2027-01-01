#pragma once

// What a draw of a model wearing a mod's look (pattern_look.h) binds for it: the part picture and its maps, in the draw's
// texture slots its material does not read, the chrome its metal reflects, and the look's colours in a uniform block of
// their own (shaders/render_model_pattern.hlsli).

#include <array>
#include <cstdint>
#include <optional>

#include "render/models/pattern_look.h"
#include "render/render_types.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render::frame {
struct FrameContext;
}

namespace detip::native::render::models {

struct ModelDraw;

// What a draw shows of its model's look (ModelDraw::pattern): nothing for a draw in the model's own colours.
struct PatternDraw {
  const PatternPicture* picture = nullptr;  // of the look the model wears, which ModelWork::worn keeps
  Sampling sampling;                        // the replaced texture's, whose addressing the pictures take
  uint8_t uv_set = 0;                       // the replaced texture's
  float glow = 0.0f;                        // how bright it glows as it is worn: none on a pinata that does not glow
  float metal = 0.0f;                       // how much of a metal it is as it is worn

  bool glows() const { return glow > 0.0f; }
};

// PatternConstants::texture w (shaders/render_model_pattern.hlsli).
constexpr uint32_t kPatternClampU = 1;
constexpr uint32_t kPatternClampV = 2;

// PatternConstants in shaders/render_model_pattern.hlsli, row for row, at fragment uniform slot 1.
struct PatternConstants {
  uint32_t texture[4] = {};  // x the part picture's slot, y the UV set, z its levels, w the kPattern* bits
  uint32_t maps[4] = {};     // x the features' slot, y their PatternMode, z the slot of the maps, w the glow's mode and, 8 bits up, the metal's
  float size[4] = {};        // xy the part picture's size in texels
  float look[4] = {};        // x how far the look has come in, y how much of the model's own glow stays, z the glow, w the metal
  std::array<uint32_t, 256> colours{};

  friend bool operator==(const PatternConstants&, const PatternConstants&) = default;
};
static_assert(sizeof(PatternConstants) == 64 + 1024);

// A picture bound at one of the draw's texture slots.
struct PatternSlot {
  uint32_t slot = 0;
  TextureBinding texture;
};

// A draw's pictures, each where it is bound.
struct PatternBinding {
  PatternSlot parts;
  std::optional<PatternSlot> features;
  std::optional<PatternSlot> maps;
  std::optional<TextureBinding> chrome;  // for the environment's slot, when the draw is metal
};

// What the look puts over a texture slot of this name; null when it leaves it alone.
const PatternPicture* PatternOver(const PatternLook& look, const char* slot_name);

// The draw's pictures bound for the frame; none for a draw without a pattern, while one of its pictures is still being read
// (*reading is then true), and where its material leaves no texture slot free (no pinata's reads more than five of the
// eight).
std::optional<PatternBinding> BindPattern(const frame::FrameContext& context, const ModelDraw& draw, const PatternLook& look, bool* reading);

// The draw's constants with its pictures bound so.
void FillPatternConstants(const WornLook& worn, const PatternDraw& draw, const PatternBinding& binding, PatternConstants& constants);

}  // namespace detip::native::render::models
