// ml_rnd_volume, native: random points in volumes and on their surfaces, from the global generator.
//
// Each takes the point out, a surface flag and the volume's extent (full sizes, centred on the origin). With the flag
// clear a point is anywhere inside; with it set the point is pushed onto the surface: a face or edge picked at random,
// or a distance of exactly 1 for the round volumes.

#include "game/ml/ml_rnd/ml_rnd_volume.h"

#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_yaw.h"
#include "core/native.h"
#include "game/ml/ml_rest.h"
#include "game/ml/ml_rest_pending.h"

namespace detip::native::ml {

namespace {

constexpr float kCuboidFaces = 7.0f;                           // 0x82161188: faces 5 and 6 are both +z
constexpr float kFrameEdges = 5.0f;                            // 0x820E6E90: edges 3 and 4 are both +z

// A random value in -extent / 2..extent / 2: span * unit + low.
float RndInExtent(float extent) {
  uint32_t* seed = mlRndGetGlobalPtr();
  const float low = extent * -0.5f;
  const float span = extent * 0.5f - low;
  const float unit = mlRndInstStepOneToTwo(seed) - 1.0f;
  return low + span * unit;
}

// A random index, 0 to count - 1, as a whole float scaled and truncated (a value past the last case is skipped).
uint32_t RndIndex(float count) {
  return static_cast<uint32_t>(fpu::ConvertToInt32TowardZero(RandomUnit() * count));
}

}  // namespace

// mlRndVolumeCuboid(out, surface, extent): a random point in the box extent, centred on the origin. On the surface,
// one of the six faces is picked and its coordinate set to +-extent / 2 (+z is twice as likely as the others).
void mlRndVolumeCuboid(mlVec* out, int32_t surface, const mlVec* extent) {
  out->x = RndInExtent(extent->x);
  out->y = RndInExtent(extent->y);
  out->z = RndInExtent(extent->z);
  if (surface == 0) {
    return;
  }
  switch (RndIndex(kCuboidFaces)) {
    case 0:
      out->x = extent->x * -0.5f;
      break;
    case 1:
      out->x = extent->x * 0.5f;
      break;
    case 2:
      out->y = extent->y * 0.5f;
      break;
    case 3:
      out->y = extent->y * -0.5f;
      break;
    case 4:
      out->z = extent->z * -0.5f;
      break;
    case 5:
    case 6:
      out->z = extent->z * 0.5f;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82249CE8, mlRndVolumeCuboid);

// mlRndVolumeEllipsoidPitchYawRange(out, surface, extent, pitchLow, pitchHigh, yawLow, yawHigh): a random point in the
// ellipsoid extent, at a random pitch and yaw in the ranges (mlRndAngle) and a random distance, 1 on the surface.
void mlRndVolumeEllipsoidPitchYawRange(mlVec* out, int32_t surface, const mlVec* extent, float pitchLow, float pitchHigh, float yawLow, float yawHigh) {
  const float pitch = mlRndAngle(pitchLow, pitchHigh);
  const float yaw = mlRndAngle(yawLow, yawHigh);
  const float distance = surface != 0 ? 1.0f : RandomUnit();
  mlVec direction = {0.0f, 0.0f, 0.0f};
  mlVecFromPitchYawRad(&direction, pitch, yaw, distance);
  *out = {extent->x * direction.x, extent->y * direction.y, extent->z * direction.z};
}
DETIP_NATIVE(sub_82249F48, mlRndVolumeEllipsoidPitchYawRange);

// mlRndVolumeXZEllipse(out, surface, extent): a random point in the ellipse extent (x and z) on the ground plane, at
// a random yaw and a random distance, 1 on the surface. extent may be out.
void mlRndVolumeXZEllipse(mlVec* out, int32_t surface, const mlV2_s* extent) {
  const float distance = surface != 0 ? 1.0f : RandomUnit();
  const float yaw = mlRndAngle(-ml::kPi, ml::kPi);
  *out = {};
  mlVecMeAddYawDist(out, yaw, distance);
  const float z = extent->y * out->z;
  out->x *= extent->x;
  out->z = z;
}
DETIP_NATIVE(sub_8224A058, mlRndVolumeXZEllipse);

// stage 1 not verified yet
// mlRndVolumeXZFrame(out, surface, extent): a random point in the rectangle extent (x and z) on the ground plane. On
// the surface, one of the four edges is picked and its coordinate set to +-extent / 2 (+z is twice as likely).
void mlRndVolumeXZFrame(mlVec* out, int32_t surface, const mlV2_s* extent) {
  const float x = RndInExtent(extent->x);
  out->y = 0.0f;
  out->x = x;
  out->z = RndInExtent(extent->y);
  if (surface == 0) {
    return;
  }
  switch (RndIndex(kFrameEdges)) {
    case 0:
      out->x = extent->x * -0.5f;
      break;
    case 1:
      out->x = extent->x * 0.5f;
      break;
    case 2:
      out->z = extent->y * -0.5f;
      break;
    case 3:
    case 4:
      out->z = extent->y * 0.5f;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8224A150, mlRndVolumeXZFrame);

// Stage 1 not verified yet.
// mlRndVolumeXTubePitchRange(out, surface, extent, pitchLow, pitchHigh): a random point in a tube along x: a unit
// direction at a random pitch (no yaw) scaled by extent in y and z, random fractions of it inside, and a random x in
// -extent.x / 2..extent.x / 2.
void mlRndVolumeXTubePitchRange(mlVec* out, int32_t surface, const mlVec* extent, float pitchLow, float pitchHigh) {
  const float pitch = mlRndAngle(pitchLow, pitchHigh);
  *out = {};
  mlVecFromPitchYawRad(out, pitch, 0.0f, 1.0f);
  out->x = RndInExtent(extent->x);
  const float y_scale = surface != 0 ? extent->y : RandomUnit() * extent->y;
  out->y *= y_scale;
  const float z_scale = surface != 0 ? extent->z : RandomUnit() * extent->z;
  out->z *= z_scale;
}
DETIP_NATIVE(sub_8224A330, mlRndVolumeXTubePitchRange);

// mlRndInstSeed(seed): a seed from the clock: the performance counter's ticks since start up.
void mlRndInstSeed(uint32_t* seed) {
  const uint64_t now = platform::QueryPerformanceCounter();
  const uint64_t start = platform::StartupPerformanceCounter();
  *seed = static_cast<uint32_t>(now - start);
}
DETIP_NATIVE(sub_82249C48, mlRndInstSeed);

}  // namespace detip::native::ml
