#pragma once

// The look of a mod's custom variant (docs/native_fabric_variants.md 4), which the game's side makes from a pattern and a
// palette and gives the model it draws (game/scenegraph/scenegraph.h scenegraphDrawSetLook).
//
// A pattern is a part picture (textures/pattern_textures.h) over one of the model's colour textures: each of its greys is a
// part's number. The look's 256 colours say what colour each number is. Beside its parts a picture may show the pinata's own
// face, glow and be metal.

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "render/render_types.h"

namespace detip::native::render::models {

// How a pattern reads one of its extra pictures (kPatternMode* in shaders/render_model_pattern.hlsli).
enum class PatternMode : uint8_t {
  kNone,    // it has none
  kMask,    // how much of it there is, white the most; the colour is the part's, or the pinata's own for its face
  kColour,  // its own colours, by their alpha
  kFull,    // everywhere, without a picture
};

// What a pattern puts over one of a model's texture slots, by the name the model gives the slot (its texture mapping's),
// compared without case.
struct PatternPicture {
  std::string slot;
  TextureId parts;
  TextureId features;  // where the pinata's own eyes and mouth show through, or a face of the pattern's own
  PatternMode features_mode = PatternMode::kNone;
  TextureId maps;  // the glow, its amount or its colour, in red, green and blue, and how much is metal in alpha
  PatternMode glow_mode = PatternMode::kNone;
  float glow = 0.0f;  // how bright it glows
  PatternMode metal_mode = PatternMode::kNone;
  float metal = 0.0f;  // how much of a metal it is, 0 to 1
  // The pattern in the palette's colours, small, for what reads a texture without the pattern's shader: the glow as it is
  // drawn, before its brightness, which the ray traced lights and Emissive Lights shine with, and the surface's colours,
  // which the ray traced bounce takes.
  TextureId light;
  TextureId surface;
};

// What a custom variant looks like. Made once and never changed: the render thread reads it while the game makes the next.
struct PatternLook {
  std::vector<PatternPicture> pictures;
  std::array<uint32_t, 256> colours{};  // each grey's colour, RGBA8 with red in the low byte
  TextureId chrome;                     // the cube its metal reflects
  bool own_velvet = false;              // the velvet, the soft paper rim, tinted in a colour of its own
  std::array<float, 3> velvet = {1.0f, 1.0f, 1.0f};
  bool own_wild = false;                // it takes the place of the wild look, so the game does not grey it
  bool keep_game_glow = false;          // the model's own glow stays under it, else it fades out as the look comes in
};

// A look as a model wears it: how far it has come in, 0 to 1.
struct WornLook {
  std::shared_ptr<const PatternLook> look;
  float blend = 1.0f;
  explicit operator bool() const { return look != nullptr && blend > 0.0f; }
};

}  // namespace detip::native::render::models
