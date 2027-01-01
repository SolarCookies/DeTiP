#pragma once

// The picture a stage is drawn into: a render texture of its own, larger than it is shown so its edges come out smooth,
// drawn by one offscreen pass of the game's open frame.

#include <cstdint>
#include <functional>
#include <optional>

#include <imgui.h>

#include "fabric/ui/stage.h"
#include "game/modding/ui/stage/stage_view.h"
#include "render/render_types.h"

namespace detip::native::modding::ui {

class PictureTarget {
 public:
  PictureTarget() = default;
  ~PictureTarget();
  PictureTarget(const PictureTarget&) = delete;
  PictureTarget& operator=(const PictureTarget&) = delete;

  // Takes a size to be shown at, and gives the one to draw at. False when there is no texture to be had.
  bool Fit(ImVec2 shown, uint32_t* width, uint32_t* height);
  // Everything recorded between the two is drawn into it. False when the device has another pass open.
  bool Begin(const StageView& view);
  void End();

  bool drawn() const { return drawn_; }
  fabric::ui::StagePicture Shown() const;
  // What was drawn last, read back (Stage::Copy).
  void Copy(std::function<void(std::optional<fabric::ui::Image>)> done) const;

 private:
  void Release();

  render::TextureId texture_;
  uint32_t texture_width_ = 0;
  uint32_t texture_height_ = 0;
  uint32_t width_ = 0;
  uint32_t height_ = 0;
  bool drawn_ = false;
};

// The floor: a grid on the ground around the origin, fading out, seen from above and below. Within a picture's pass.
void DrawFloor(const StageView& view, float cell);

}  // namespace detip::native::modding::ui
