// support_hit, native: hit tests the support code shares: the floor height under a point, and a velocity bounced off a
// surface.

#include <cstdint>

#include "core/native.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kFloorFlags = 8;    // what the floor test collides with
constexpr float kAbove = 100.0f;       // 0x8215C72C, how far above the point the test starts
constexpr float kFloorEnd = -100.0f;   // 0x8215C71C, the height the test ends at

}  // namespace

// supportHitGetFloorHeight(scene, pos, radius, hitOut): a sphere of radius dropped from 100 above pos down to -100;
// *hitOut tells whether it hit, and the result is the height it stopped at less the radius (0 when nothing was hit).
// The hit workspace is let go as sceneObjHitUnlock does it, which the original inlines.
float supportHitGetFloorHeight(app::appScene_s* scene, const ml::mlVec* pos, float radius, uint32_t* hitOut) {
  float height = 0.0f;
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
  const ml::mlVec start{pos->x, pos->y + kAbove, pos->z};
  ml::mlVec end{pos->x, kFloorEnd, pos->z};
  if (scene::sceneObjHitTestMovingSphere(hit, &start, &end, radius, kFloorFlags, 0) != 0) {
    height = end.y - radius;
    *hitOut = 1;
  } else {
    *hitOut = 0;
  }
  scene::sceneObjHitUnlock(hit);
  return height;
}
DETIP_NATIVE(sub_8228C928, supportHitGetFloorHeight);

// supportHitBounce(normal, velocity, damping): the velocity reflected about the normal (twice its projection on the
// normal, less the velocity's reverse), then scaled by damping. The two may be the same vector.
void supportHitBounce(const ml::mlVec* normal, ml::mlVec* velocity, float damping) {
  const ml::mlVec reverse = -*velocity;
  *velocity = (*normal * (Dot(*normal, reverse) * 2.0f) - reverse) * damping;
}
DETIP_NATIVE(sub_8228CA18, supportHitBounce);

}  // namespace detip::native::support
