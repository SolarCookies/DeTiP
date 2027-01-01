// scene_extent, native: the bounds of the scene's background: whether a position is inside them, and the floor under a
// position, found by a ray down through them.

#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {


// The surfaces the floor ray stops at.
constexpr uint32_t kFloorMask = 12;

}  // namespace

// sceneExtentTestBackgroundBoundingBox(extentWorkspace, position): whether position is inside the background's bounds
// (min included, max not); 1 without bounds.
int32_t sceneExtentTestBackgroundBoundingBox(const sceneExtentWorkspace_s* extentWorkspace, const ml::mlVec* position) {
  const sceneExtentBounds_s& bounds = extentWorkspace->bgBound;
  if (bounds.isValid == 0) {
    return 1;
  }
  if (position->x < bounds.min.x || !(position->x < bounds.max.x)) {
    return 0;
  }
  if (position->y < bounds.min.y || !(position->y < bounds.max.y)) {
    return 0;
  }
  if (position->z < bounds.min.z) {
    return 0;
  }
  return position->z < bounds.max.z ? 1 : 0;
}
DETIP_NATIVE(sub_8225EEE0, sceneExtentTestBackgroundBoundingBox);

// sceneExtentGetSafeFloorPositionFromXZ(extentWorkspace, position): position moved to where a ray from the top of the
// bounds down to their bottom, at its x and z, first hits the floor (left as it is without a hit); the origin and 0
// without bounds.
int32_t sceneExtentGetSafeFloorPositionFromXZ(const sceneExtentWorkspace_s* extentWorkspace, ml::mlVec* position) {
  const sceneExtentBounds_s& bounds = extentWorkspace->bgBound;
  const float bottom = bounds.min.y;
  if (bounds.isValid == 0) {
    *position = {};
    return 0;
  }
  const float top = bounds.max.y;
  ml::mlVec from{position->x, top, position->z};
  ml::mlVec to{position->x, bottom, position->z};
  sceneObjHitWorkspace_s* hits = sceneObjHitLock(&extentWorkspace->scene->objhit);
  if (sceneObjHitTestMovingPoint(hits, &from, &to, kFloorMask, 0) != 0) {
    *position = to;
  }
  sceneObjHitUnlock(hits);
  return 1;
}
DETIP_NATIVE(sub_8225EF58, sceneExtentGetSafeFloorPositionFromXZ);

}  // namespace detip::native::scene
