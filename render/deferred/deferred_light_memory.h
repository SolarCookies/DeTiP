#pragma once

// The lights of glowing things off the view (docs/native_deferred.md 11.22). A glowing model's light, and each glowing
// part's (the improved lighting's Emissive Lights: deferred_lighting.h PointLight::source), comes from the model's draw,
// and the game draws only what the camera's frustum holds (avatarIsVisible). So a lantern, a glowing flower or a Sherbat
// just off the edge of the screen took its light with it, and its pool on the ground still in view went out: lights
// popped in and out as the camera turned.
//
// The memory keeps each such light as it was last drawn, and lights it again on a frame its model is not drawn, while
// its bounds are not well inside the view (where its model would be drawn if it were still there): a static thing's for
// kStillFrames, a pinata's (which walks on) for kMovingFrames. A camera that jumps (a cut to another view or scene)
// forgets them all.
//
// Render thread only; the lights are copies the renderer made, nothing goes back to the game.

#include <cstdint>
#include <unordered_map>

#include "render/deferred/deferred_lighting.h"
#include "render/render_types.h"

namespace detip::native::render::deferred {

class LightMemory {
 public:
  // Once the fill has gathered the frame's lights into `lights`: the ones of glowing things it saw remembered, and the
  // remembered ones whose models went off the view added back. `view` is the camera the fill drew with.
  void Recall(const View& view, uint64_t frame, LightTable& lights);

  void Clear() {
    remembered_.clear();
    have_camera_ = false;
  }

 private:
  struct Remembered {
    PointLight light;
    uint64_t seen = 0;  // the frame it was last drawn in
  };
  std::unordered_map<uint32_t, Remembered> remembered_;  // by PointLight::source
  float camera_[3] = {};
  bool have_camera_ = false;
  uint64_t last_frame_ = 0;
};

}  // namespace detip::native::render::deferred
