// support_pinata_cursor, native: the garden cursor: whether an avatar may be put down where it is, and moving the cursor
// (and its camera) out of a sub garden to its exit or the closest pinata.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_garden;
namespace {

constexpr int32_t kTagClosestPinata = 2167;
constexpr scene::scenePinataSearchFlags_s kClosestPinataFlags = {0, 0, 0};  // 0x820DA08C
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};                          // mlVecConstOrigin
constexpr float kExitStep = 20.0f;                                         // 0x8215C718
constexpr float kExitStepBack = -20.0f;                                    // 0x82161780
constexpr float kMarginScale = 2.0f;                                       // 0x820E6F80
constexpr float kMarginExtra = 40.0f;                                      // 0x820E6E9C

// The cursor a cursor acts as: the one it stands for when it is remote.
cursor::cursorInst_s* ActingCursor(cursor::cursorInst_s* cursor) {
  if (cursor::cursorInstGetRemote(cursor) != 0) {
    return cursor::cursorInstGetPartnerCursor(cursor);
  }
  return cursor;
}

}  // namespace

// supportPinataCursorCanBePlaced(avatar, scene, useModel): nonzero when the avatar may be put down where it is: always in
// a sub garden, else when its footprint (from its model, or its bounding sphere) is on no occupied zone and on no solid
// ground.
uint32_t supportPinataCursorCanBePlaced(avatar::avatarInst_s* avatar, app::appScene_s* scene, uint32_t useModel) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  float radius = 0.0f;
  if (useModel != 0) {
    radius = std::fabs(avatar->_model.scale.z * avatar->_extent.animatedCylinder.radius * avatar->scale.z);
  } else {
    ml::mlVec centre;
    avatar::avatarExtentGetBoundingSphereTransformed(avatar, &centre, &radius);
  }
  if (supportSceneIsThisASubGardenScene(scene) != 0) {
    return 1;
  }
  if (supportPinataAStarIsZoneOccupied(scene, &pos, radius) != 0) {
    return 0;
  }
  return scene::sceneAStarIsPositionRadiusNoneSolid(&scene->aStar, &pos, radius, nullptr) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82576318, supportPinataCursorCanBePlaced);

// supportPinataCursorMoveCursorOutOfSubGarden(cursor): a remote cursor moved to its sub garden's exit; a local one moved,
// camera and all, to the closest pinata.
void supportPinataCursorMoveCursorOutOfSubGarden(cursor::cursorInst_s* cursor) {
  ml::mlVec pos;
  if (cursor::cursorInstGetRemote(cursor) != 0) {
    meGetSubGardenExitPos(cursor, &pos, 1, 0);
    cursor::cursorInstSetPosAndRot(cursor, &pos, nullptr, 0);
    return;
  }
  float found = 0.0f;
  pos = *cursor::cursorInstGetPos(cursor);
  avatar::avatarInst_s* const pinata = scene::scenePinataSearchFindClosestPinataTag(cursor::cursorInstGetScene(cursor), nullptr, &pos, kTagClosestPinata, 0, &found, &kClosestPinataFlags, 0, 0.0f);
  avatar::avatarPosGet(pinata, &pos);
  meSetCursorCameraTowards(cursor, &pos);
}
DETIP_NATIVE(sub_825763D8, supportPinataCursorMoveCursorOutOfSubGarden);

// meSetCursorCameraTowards(cursor, pos) (name proposed): the cursor's camera turned to face pos (its yaw from the
// origin, in degrees) and the cursor moved there. Its pitch, default distance and default height are handed back as
// they are.
void meSetCursorCameraTowards(cursor::cursorInst_s* cursor, const ml::mlVec* pos) {
  float yaw = 0.0f;
  ml::mlVecGetYawTo(&kOrigin, pos, &yaw);
  yaw *= ml::kRadiansToDegrees;
  const cursor::cursorCamera_s* const camera = cursor::cursorInstGetCamera(ActingCursor(cursor));
  const float pitch = cursor::cursorCameraGetPitch(camera);
  const float distance = cursor::cursorCameraGetDistanceDefault(camera);
  const float height = cursor::cursorCameraGetHeightDefault(camera);
  cursor::cursorCamera_s* const target = cursor::cursorInstGetCamera(ActingCursor(cursor));
  cursor::cursorCameraSetTargetInfo(target, &pitch, &distance, &height, &yaw, 1);
  cursor::cursorInstSetPosAndRot(cursor, pos, nullptr, 0);
}
DETIP_NATIVE(sub_82576498, meSetCursorCameraTowards);

// meGetSubGardenExitPos(cursor, pos, toExit, toEntrance) (name proposed): where a cursor leaving a sub garden goes: 20 in
// front of it toward the exit or the entrance side, else a step of the markers' size plus 40 sideways from the main
// camera; clamped inside the garden less the markers' size. A remote cursor acts as its scene's first player's cursor
// (the original reads one through low memory for a scene without a pinata workspace; natively there is none then).
void meGetSubGardenExitPos(cursor::cursorInst_s* cursor, ml::mlVec* pos, uint32_t toExit, uint32_t toEntrance) {
  cursor::cursorInst_s* acting = cursor;
  if (cursor::cursorInstGetRemote(cursor) != 0) {
    acting = SceneFirstCursor(cursor::cursorInstGetScene(cursor));
  }
  const cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(acting);
  const float first = cursor::cursorInstGetReach(cursor::cursorMarkerGetFirstCursor(marker));
  const float second = cursor::cursorInstGetReach(cursor::cursorMarkerGetSecondCursor(marker));
  const float size = std::max(second, first);
  const float margin = size * kMarginScale + kMarginExtra;
  const ml::mlVec* const at = cursor::cursorInstGetPos(acting);
  if (toExit != 0) {
    *pos = {at->x, 0.0f, at->z - kExitStep};
  } else if (toEntrance != 0) {
    const float z = at->z;
    const float step = z > 0.0f ? kExitStep : kExitStepBack;
    *pos = {at->x, 0.0f, z + step};
  } else {
    const ml::mlVec& dir = cam::camMainGetWorkspace()->dirVec;
    const float xZero = dir.x * 0.0f;
    const float yZero = dir.y * 0.0f;
    ml::mlVec side{yZero - dir.z, dir.z * 0.0f - xZero, dir.x - yZero};
    ml::mlVecMeNormalize(&side);
    ml::mlVecMeSetLength(&side, margin);
    *pos = *at + side;
  }
  app::appScene_s* const scene = cursor::cursorInstGetScene(acting);
  const float x = pos->x;
  const float z = pos->z;
  pos->y = 0.0f;
  const int32_t halfSize = garden::gardenMainGetExtent(scene->game->garden);
  const float limit = static_cast<float>(halfSize) - size;
  const float low = -limit;
  pos->x = std::min(std::max(low, x), limit);
  pos->z = std::min(std::max(low, z), limit);
}
DETIP_NATIVE(sub_82576578, meGetSubGardenExitPos);

}  // namespace detip::native::support
