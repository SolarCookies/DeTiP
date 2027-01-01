#pragma once

// A record that turns its pass to another view for the records after it in the pass: several views drawn into one
// target, each into its own part (the point light's cube shadow, whose six faces lie side by side in one map,
// frame_targets.h). The view's viewport names the part, in the game's pixels; the records draw with its matrices.

#include "render/render_frame.h"

namespace detip::native::render::frame {

class ViewWork final : public Work {
 public:
  explicit ViewWork(const View& view) : view_(view) {}

  bool Record(FrameContext& context) const override;  // frame_view_work.cpp

 private:
  View view_;
};

}  // namespace detip::native::render::frame
