#pragma once

// A light that shines one way, packed in one word: what the lights' buffer has room for beside a light's place, reach and
// colour (deferred_lighting.cpp, BuildPointLights), and what a captured light of the game's has in its colour's w, which the
// game leaves unread. 0 is a light that shines all round.
//
// Its bits, as shaders/render_light_cone.hlsli reads them: 1 that it is a cone, 10 and 10 its direction folded into a square,
// 7 half its angle and 4 how much of it fades at its edge.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace detip::native::render::deferred {

// `direction` is the way it shines, of any length; `half_angle` in radians, up to a quarter turn; `softness` 0 for a hard
// edge to 1 for one that fades from the middle.
inline uint32_t PackLightCone(const float (&direction)[3], float half_angle, float softness) {
  const auto bits = [](float share, uint32_t most) { return static_cast<uint32_t>(std::lround(std::clamp(share, 0.0f, 1.0f) * static_cast<float>(most))); };
  const float length = std::max(std::fabs(direction[0]) + std::fabs(direction[1]) + std::fabs(direction[2]), 1e-6f);
  float x = direction[0] / length;
  float y = direction[1] / length;
  if (direction[2] < 0.0f) {
    const float folded_x = (1.0f - std::fabs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
    y = (1.0f - std::fabs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
    x = folded_x;
  }
  return 1u | bits(x * 0.5f + 0.5f, 1023) << 1 | bits(y * 0.5f + 0.5f, 1023) << 11 | bits(half_angle / (std::numbers::pi_v<float> * 0.5f), 127) << 21 | bits(softness, 15) << 28;
}

}  // namespace detip::native::render::deferred
