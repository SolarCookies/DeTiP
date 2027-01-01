#include "fabric/ui/stage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace detip::native::fabric::ui {
namespace {

// The nearest and furthest a thing is seen, in distances to the target.
constexpr float kNear = 0.02f;
constexpr float kFar = 40.0f;
constexpr float kRoomAround = 1.1f;  // how much larger than its box a thing is framed
constexpr float kSmallestRadius = 0.1f;

float FocalLength() { return 1.0f / std::tan(StageCamera::kFieldOfView * std::numbers::pi_v<float> / 360.0f); }

}  // namespace

float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 Cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float LengthOf(const Vec3& a) { return std::sqrt(Dot(a, a)); }

Vec3 DirectionOf(float yaw, float pitch) { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)}; }

void LookAt(StageLook& look, const Vec3& low, const Vec3& high, float aspect) {
  const float radius = std::max(LengthOf(high - low) * 0.5f, kSmallestRadius);
  look.target = (low + high) * 0.5f;
  // Whole across the picture as well when that is the narrower way.
  const float up = StageCamera::kFieldOfView * std::numbers::pi_v<float> / 360.0f;
  const float across = std::atan(std::tan(up) * aspect);
  look.distance = radius * kRoomAround / std::sin(std::min(up, across));
}

StageCamera::StageCamera(const StageLook& look) : back(DirectionOf(look.yaw, look.pitch)), distance(look.distance), near_plane(look.distance * kNear), far_plane(look.distance * kFar) {
  eye = look.target + back * distance;
  right = {std::cos(look.yaw), 0.0f, -std::sin(look.yaw)};
  up = Cross(back, right);
}

bool StageCamera::Project(const Vec3& place, ImVec2 size, ImVec2* at) const {
  const Vec3 seen = place - eye;
  const float depth = -Dot(seen, back);
  if (depth < near_plane) return false;
  const float scale = FocalLength() * size.y * 0.5f / depth;
  *at = ImVec2(size.x * 0.5f + Dot(seen, right) * scale, size.y * 0.5f - Dot(seen, up) * scale);
  return true;
}

float StageCamera::StepAtTarget(float height) const { return 2.0f * distance / (FocalLength() * std::max(height, 1.0f)); }

}  // namespace detip::native::fabric::ui
