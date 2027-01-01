// support_astar, native: free spots found on the A* map around a point, by trying directions in turn: a fan of yaws
// either side of a facing (a sector of a ring, a cylinder search when a radius is given), and a line from a point
// turned until nothing blocks it.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_target.h"
#include "game/scene/scene_region_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

namespace {

constexpr float kTenthPi = 0.314159274f;      // 0x82161A10: the turn when no better one is known
constexpr double kAlmostHalf = 0.49999999;     // 0x821611A0
constexpr double kTwoPi = 6.283185307179586;   // 0x821612B0

constexpr int32_t kLineTries = 20;

// The visibility check's flags: 1, or the debug override's flags (0x82C4EBAC) while it is set (0x83DBD380).
constexpr uint32_t kVisibilityFlagsDefault = 1;

template <typename T>
T* AsPointer(uintptr_t word) {
  return reinterpret_cast<T*>(word);
}

}  // namespace

// meIsSpotUnoccupied(scene, pos, yaw, near, far, radius, height, words): whether the A* map has a free spot about the
// middle of the ring between near and far along yaw from pos. The search runs from that middle point within half the
// ring's width: a cylinder search when radius is above zero, else a position search. The words are the caller's region,
// own region, out, jitter, flags, tag, surface table and closest (supportAStarSearchForUnoccupiedWithSectorExpandEx),
// placed as the original's argument slots put them (0x82287CA8: the cylinder search gets the closest word as its
// prefer nearest and 0 for its visibility test, the position search the jitter word). No search runs without an out.
uint32_t meIsSpotUnoccupied(app::appScene_s* scene, const ml::mlVec* pos, float yaw, float near, float far, float radius, float height, const supportAStarSpotWords_s* spotWords) {
  const supportAStarSpotWords_s& words = *spotWords;
  const float halfWidth = (far - near) * 0.5f;
  ml::mlVec middle = *pos;
  ml::mlVecMeAddYawDist(&middle, yaw, halfWidth + near);
  if (words.c == 0) {
    return 0;
  }
  scene::sceneAStarWorkspace_s* aStar = app::appSceneGetAStar(scene);
  int32_t found = 0;
  const auto* region = AsPointer<const scene::sceneRegion_s>(words.a);
  const auto* ownRegion = AsPointer<const scene::sceneRegion_s>(words.b);
  auto* out = AsPointer<ml::mlVec>(words.c);
  const auto flags = static_cast<uint32_t>(words.e);
  const auto tag = static_cast<uint32_t>(words.f);
  const auto* surfaceTable = AsPointer<const astar::aStarSurfaceTable_s>(words.g);
  const bool cylinder = radius > 0.0f;
  if (cylinder) {
    found = scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(aStar, pos, &middle, 0.0f, halfWidth, radius, region, ownRegion, out, flags, tag, height, surfaceTable, static_cast<int32_t>(words.h), 0);
  } else {
    found = scene::sceneAStarGetUnoccupiedPositionWithinRadiusSource(aStar, pos, &middle, 0.0f, halfWidth, region, ownRegion, out, flags, tag, height, surfaceTable, static_cast<uint32_t>(words.d), static_cast<uint32_t>(words.h));
  }
  return found != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82287CA8, meIsSpotUnoccupied);

// supportAStarSearchForUnoccupiedWithSectorExpandEx(scene, pos, yaw, step, steps, near, far, radius, height, region,
// ownRegion, out, d, flags, tag, surfaceTable, closest): the first free spot in a fan of yaws around yaw. The facing
// itself is tried first, then for each of steps the yaw turned by that many steps to one side and to the other; which
// side comes first is picked at random once. Returns 1 when a spot was found. The last eight are handed to the spot
// test as they are (their names are what the callers pass).
uint32_t supportAStarSearchForUnoccupiedWithSectorExpandEx(app::appScene_s* scene, const ml::mlVec* pos, float yaw, float step, int32_t steps, float near, float far, float radius, float height, const scene::sceneRegion_s* region, const scene::sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t d, uint32_t flags, uint32_t tag, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t closest) {
  const supportAStarSpotWords_s words{reinterpret_cast<uintptr_t>(region), reinterpret_cast<uintptr_t>(ownRegion), reinterpret_cast<uintptr_t>(out), d, flags, tag, reinterpret_cast<uintptr_t>(surfaceTable), closest};
  if (meIsSpotUnoccupied(scene, pos, yaw, near, far, radius, height, &words) != 0) {
    return 1;
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
  *seed = next;
  const float side = static_cast<int32_t>(next) > 0 ? 1.0f : -1.0f;
  const float signedStep = side * step;
  for (int32_t turn = 1; turn <= steps; ++turn) {
    const float offset = static_cast<float>(turn) * signedStep;
    if (meIsSpotUnoccupied(scene, pos, offset + yaw, near, far, radius, height, &words) != 0) {
      return 1;
    }
    if (meIsSpotUnoccupied(scene, pos, yaw - offset, near, far, radius, height, &words) != 0) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82287AD8, supportAStarSearchForUnoccupiedWithSectorExpandEx);

// supportAStarGetUnoccupiedLineFromPoint(scene, point, angle, out, distance): out set to the point distance away from
// point along the yaw *angle, turned up to 20 times until the A* visibility check finds the line from point to it
// clear. A blocked line turns by the asin of one over its length when that is short (under pi / 4 long), else by
// pi / 10, and the angle is wrapped to a turn. Returns 1 with *angle set to the clear line's yaw, else 0 (out is left
// at the last line tried). (The original's r5 and r6 carry nothing.)
uint32_t supportAStarGetUnoccupiedLineFromPoint(app::appScene_s* scene, const ml::mlVec* point, float* angleOut, ml::mlVec* out, float distance) {
  float angle = *angleOut;
  for (int32_t tries = 0; tries < kLineTries; ++tries) {
    const float across = math::mathSin(static_cast<double>(angle));
    const float sideways = across * distance;
    const float along = math::mathCos(static_cast<double>(angle));
    const float forward = along * distance;
    const float x = point->x;
    const float z = point->z;
    const scene::sceneVisibilityAStarDebug_s* const debug = scene::sceneVisibilityAStarGetDebug();
    *out = {x + sideways, point->y, z + forward};
    const uint32_t flags = debug->overridden != 0 ? debug->flags : kVisibilityFlagsDefault;
    ml::mlVec lastClear{};
    if (scene::_sceneVisibilityAStarPPCheck(scene, point, out, flags, nullptr, &lastClear, 0, nullptr) != 0) {
      *angleOut = angle;
      return 1;
    }
    const float length = Distance(*out, *point);
    float turned;
    if (length > 0.0f && length < ml::kQuarterPi) {
      const float ratio = 1.0f / length;
      if (!(ratio < 1.0f)) {
        turned = ml::kHalfPi + angle;
      } else if (!(ratio > -1.0f)) {
        turned = -ml::kHalfPi + angle;
      } else {
        turned = math::mlTrigASin(ratio) + angle;
      }
    } else {
      turned = angle + kTenthPi;
    }
    // The angle wrapped to one turn: fctid of turns - 0.49999999, in the current rounding mode.
    const float turns = turned * ml::kInverseTwoPi;
    const float whole = static_cast<float>(ml::fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf));
    angle = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
  }
  return 0;
}
DETIP_NATIVE(sub_82287DE8, supportAStarGetUnoccupiedLineFromPoint);

}  // namespace detip::native::support
