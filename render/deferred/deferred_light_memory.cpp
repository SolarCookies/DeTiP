#include "render/deferred/deferred_light_memory.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "render/render_matrix.h"

namespace detip::native::render::deferred {

namespace {

// How long a light is kept while its model is off the view: a still thing's (a lantern, a glowing flower, the sign's
// bulbs) half a minute at 60 frames a second, a pinata's (which walks on) under a second.
constexpr uint64_t kStillFrames = 1800;
constexpr uint64_t kMovingFrames = 45;
// A camera that moves further than this in a frame has cut to another view: every light is forgotten.
constexpr float kCameraJump = 250.0f;
// A light whose middle shows this far inside the screen (in normalised device units) would have its model drawn if it
// were still there: one that is not drawn has gone.
constexpr double kWellInside = 0.8;

bool CameraOf(const View& view, float camera[3]) {
  double rows[4][4];
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      rows[r][c] = view.view.m[r][c];
    }
  }
  float inverse[4][4];
  if (!InvertRows(rows, inverse)) {
    return false;
  }
  for (int axis = 0; axis < 3; ++axis) {
    camera[axis] = inverse[3][axis];
  }
  return true;
}

// Whether a light's middle shows well inside the view.
bool WellInside(const double view_projection[4][4], const PointLight& light) {
  double clip[4];
  for (int c = 0; c < 4; ++c) {
    clip[c] = light.position[0] * view_projection[0][c] + light.position[1] * view_projection[1][c] + light.position[2] * view_projection[2][c] + view_projection[3][c];
  }
  if (clip[3] <= 1e-3) {
    return false;
  }
  return std::fabs(clip[0] / clip[3]) < kWellInside && std::fabs(clip[1] / clip[3]) < kWellInside;
}

}  // namespace

void LightMemory::Recall(const View& view, uint64_t frame, LightTable& lights) {
  float camera[3];
  if (!CameraOf(view, camera)) {
    Clear();
    return;
  }
  const float moved = have_camera_ ? std::sqrt((camera[0] - camera_[0]) * (camera[0] - camera_[0]) + (camera[1] - camera_[1]) * (camera[1] - camera_[1]) + (camera[2] - camera_[2]) * (camera[2] - camera_[2])) : 0.0f;
  if (have_camera_ && (moved > kCameraJump || frame > last_frame_ + 1)) {
    remembered_.clear();
  }
  for (int axis = 0; axis < 3; ++axis) {
    camera_[axis] = camera[axis];
  }
  have_camera_ = true;
  last_frame_ = frame;

  // The glowing things' lights the fill saw this frame.
  for (const PointLight& light : lights.points()) {
    if (light.source != 0) {
      remembered_[light.source] = {light, frame};
    }
  }
  // The ones it did not: lit again while their models are off the view, else forgotten.
  double view_projection[4][4];
  MultiplyRows(view.view.m, view.projection.m, view_projection);
  std::vector<PointLight> recalled;
  for (auto it = remembered_.begin(); it != remembered_.end();) {
    const Remembered& kept = it->second;
    if (kept.seen == frame) {
      ++it;
      continue;
    }
    const uint64_t most = kept.light.moves ? kMovingFrames : kStillFrames;
    if (frame - kept.seen > most || WellInside(view_projection, kept.light)) {
      it = remembered_.erase(it);
      continue;
    }
    recalled.push_back(kept.light);
    ++it;
  }
  // In the order of their sources, so a frame's lights come in the same order from run to run.
  std::sort(recalled.begin(), recalled.end(), [](const PointLight& a, const PointLight& b) { return a.source < b.source; });
  for (const PointLight& light : recalled) {
    lights.AddPoint(light);
  }
}

}  // namespace detip::native::render::deferred
