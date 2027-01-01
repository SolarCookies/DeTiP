// cursor_camera_ida, native: the main cursor camera's tick (the camera avatar moved to the cursor, then turned, tilted
// and zoomed by the controls unless the cursor's locks hold them, ticked and the view recalculated) and its three
// steps. Retail 0x822C1B18 to 0x822C2048, never decompiled in stage 1 game/cursor/cursor_camera.cpp, so converted
// straight from the IDB.
//
// The camera's distance is handed to the pincam body as its wanted pitch and its height as its wanted distance, in the
// crossed way cursor_camera_types.h describes.
//
// Native only: the mouse turns and zooms the camera on top of the controls (cursor_camera_mouse.h).

#include "game/cursor/cursor_camera_ida.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera_mouse.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/entity/entity_pincam_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using entity::entityBodyPincamInst_s;
namespace fpu = ml::fpu;

// The yaw wrapped into whole turns: 1 / 360 (0x821612A8), just under a half (0x821611A0) and 360 (0x821612A0), as
// cursorCameraSetTargetInfo wraps it.
constexpr double kDegreesToTurns = std::bit_cast<double>(0x3F66C16C16C16C17ull);
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);
constexpr double kTurnDegrees = 360.0;

// The controls' inputs each step reads: the yaw, the pitch (the camera's distance) and the zoom (its height).
constexpr uint32_t kInputYaw = 2;
constexpr uint32_t kInputPitch = 3;
constexpr uint32_t kInputZoom = 4;

// The cursor's lock bits the tick tests: everything, the position, the yaw, the pitch and the zoom.
constexpr uint32_t kLockCamera = 0x10;
constexpr uint32_t kLockPosition = 0x100;
constexpr uint32_t kLockYaw = 0x20;
constexpr uint32_t kLockPitch = 0x40;
constexpr uint32_t kLockZoom = 0x80;

// The camera avatar's pincam body, read again for each store as the original does.
entityBodyPincamInst_s* Body(const cursorCamera_s* camera) {
  return entity::EntityPincamBodyOf(actor::ActorOf(camera->avatar.get())->body);
}

// An input's change this step: the scene's step (none while it is paused) times the input's sensitivity and value,
// and for a cursor of another box its scale too. The yaw and pitch take a NaN pause as paused, the zoom as running.
float InputDelta(const cursorControls_s* controls, uint32_t input, bool nanPauses) {
  const cursorInst_s* cursor = controls->cursor;
  const app::appScene_s* scene = cursor->base.scene;
  const float pause = scene->timer.pauseTimer;
  const bool paused = nanPauses ? !(pause <= 0.0f) : pause > 0.0f;
  float step = 0.0f;
  if (!paused) {
    step = scene->timer.scale * app::appGetDeltaTick();
  }
  const cursorControlInput_s& in = controls->inputs[input];
  float delta = in.sensitivity * step * in.value;
  if (!util::IsLocal(cursor)) {
    delta *= in.scale;
  }
  return delta;
}

// fsel(a - b, a, b) then fsel(x - c, c, x): a value kept to [least, most], NaN taken as the least.
float Clamp(float value, float least, float most) {
  return std::min(std::max(least, value), most);
}

}  // namespace

// meCursorCamCalculateYaw(camera, controls): the yaw turned by the yaw input, wrapped into [0, 360) degrees and handed
// to the camera avatar as its wanted yaw. Nothing when it does not move. Native only: the mouse turns it too.
void meCursorCamCalculateYaw(cursorCamera_s* camera, cursorControls_s* controls) {
  const float delta = InputDelta(controls, kInputYaw, true) + cursorCameraMouseTakeYaw();
  if (delta == 0.0f) {
    return;
  }
  camera->yaw += delta;
  const double turns = static_cast<double>(camera->yaw) * kDegreesToTurns;
  const double whole = static_cast<double>(static_cast<float>(fpu::ConvertToInt64(turns - kAlmostHalf)));
  const float degrees = static_cast<float>((turns - whole) * kTurnDegrees);
  camera->yaw = degrees;
  entity::entityMindPincamGoalAvatarCamSetWantedYaw(camera->avatar, degrees);
}
DETIP_NATIVE(sub_822C1B18, meCursorCamCalculateYaw);

// meCursorCamCalculatePitch(camera, controls): the distance moved by the pitch input and kept within its limits, then
// the limits and the distance handed to the camera avatar's body. Native only: the mouse moves it too.
void meCursorCamCalculatePitch(cursorCamera_s* camera, cursorControls_s* controls) {
  const float delta = InputDelta(controls, kInputPitch, true) + cursorCameraMouseTakePitch();
  if (delta != 0.0f) {
    camera->distance = Clamp(camera->distance + delta, camera->limits.distanceMin, camera->limits.distanceMax);
  }
  const float most = camera->limits.distanceMax;
  entityBodyPincamInst_s* body = Body(camera);
  body->minPitch = camera->limits.distanceMin;
  body->maxPitch = most;
  Body(camera)->wantedPitch = camera->distance;
}
DETIP_NATIVE(sub_822C1C00, meCursorCamCalculatePitch);

// meCursorCamCalculateZoom(camera, controls): the height. The advanced controls move it by the zoom input; the basic
// ones hold it at its default, raised by the followed avatar's first volume's radius (scaled by the model's and the
// avatar's depth scale) when it has one; any other type holds it at the default. It is kept within its limits, and the
// limits and the height are handed to the camera avatar's body, each raised by the larger ring of the marker's two
// tokens. Native only: in the advanced controls the mouse's wheel moves the height too.
void meCursorCamCalculateZoom(cursorCamera_s* camera, cursorControls_s* controls) {
  cursorInst_s* cursor = camera->cursor;
  switch (cursor->controls->type) {
    case kCursorControlsAdvanced:
    case kCursorControlsAdvancedCouch:
      camera->height = camera->height + InputDelta(controls, kInputZoom, false) + cursorCameraMouseTakeZoom();
      break;
    case kCursorControlsBasic:
    case kCursorControlsBasicCouch: {
      const float base = camera->limits.heightDefault;
      camera->height = base;
      const avatarInst_s* follow = camera->follow;
      if (follow == nullptr) {
        break;
      }
      const db::dbModel_s* model = follow->_model.model;
      const db::dbExtent_s* volume = model != nullptr ? model->runtime->unit5.get() : nullptr;
      if (volume != nullptr) {
        camera->height = base + std::fabs(follow->_model.scale.z * follow->scale.z * volume->boundingSphereRadius);
      } else {
        camera->height = base + 0.0f;
      }
      break;
    }
    default:
      camera->height = camera->limits.heightDefault;
      break;
  }
  const float least = camera->limits.heightMin;
  const float most = camera->limits.heightMax;
  const float height = Clamp(camera->height, least, most);
  camera->height = height;
  const cursorMarker_s* marker = cursor->marker;
  float ring = entity::CursorAvatarOf(marker->tokens[0].get())->size.current;
  const float second = entity::CursorAvatarOf(marker->tokens[1].get())->size.current;
  ring = std::max(second, ring);
  entityBodyPincamInst_s* body = Body(camera);
  body->minDistance = least + ring;
  body->maxDistance = most + ring;
  Body(camera)->wantedDistance = height + ring;
}
DETIP_NATIVE(sub_822C1CE0, meCursorCamCalculateZoom);

// cursorCameraTick(camera, controls, pos, rot): while the camera avatar's body camera is the one viewed and the
// cursor's camera lock is off, the target moved to the cursor (unless its position is locked) and the yaw, pitch and
// zoom stepped (each unless locked). Then the camera avatar's timer set from its scene's step, the avatar ticked, its
// matrix and proximity sphere rebuilt, its partition occupancy updated (unless it is spatially irrelevant) and the
// view recalculated. Whatever happened, the rotation is the view direction's pitch and yaw with no roll. Native only:
// the tick tells the mouse whether the camera has the player's pad (cursor_camera_mouse.h).
void cursorCameraTick(cursorCamera_s* camera, cursorControls_s* controls, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  cursorCameraMouseNoteTick(controls);
  cam::camMainWorkspace_s* view = cam::camMainGetWorkspace();
  if (camera->avatar != nullptr && &Body(camera)->virtualCamera == cam::camManGetWorkspace()->viewedCamera[0].get()) {
    if (cursorInstLocksIsLockSet(camera->cursor, kLockCamera) == 0) {
      if (cursorInstLocksIsLockSet(camera->cursor, kLockPosition) == 0) {
        avatar::avatarPosSet(camera->target, pos);
      }
      if (cursorInstLocksIsLockSet(camera->cursor, kLockYaw) == 0) {
        meCursorCamCalculateYaw(camera, controls);
      }
      if (cursorInstLocksIsLockSet(camera->cursor, kLockPitch) == 0) {
        meCursorCamCalculatePitch(camera, controls);
      }
      if (cursorInstLocksIsLockSet(camera->cursor, kLockZoom) == 0) {
        meCursorCamCalculateZoom(camera, controls);
      }
    }
    avatarInst_s* avatar = camera->avatar;
    if (avatar != nullptr && avatar->scene != nullptr) {
      const app::appScene_s* scene = avatar->scene;
      float step = 0.0f;
      if (scene->timer.pauseTimer <= 0.0f) {
        step = scene->timer.scale * app::appGetDeltaTick();
      }
      avatar->_timer.secs = avatar->_timer.scalar * step;
      reinterpret_cast<const avatar::avatarFunc_s*>(avatar->objectInstance.func.get())->tickX(avatar);
      avatar::avatarMtxBuild(avatar);
      avatar::avatarExtentUpdateProximitySphereScale(avatar);
      if (avatar->_partition.spatiallyIrrelevant == 0) {
        avatar::avatarPartitionUpdateOccupancy(avatar, 0);
      }
      view->viewIsDirty = 1;
      cam::meCalculateView();
    }
  }
  const ml::mlVec direction = view->dirVec;
  auto* out = const_cast<ml::mlRot_s*>(rot);
  ml::mlVecGetPitchYaw(&direction, &out->p, &out->y);
  out->r = 0.0f;
}
DETIP_NATIVE(sub_822C1E88, cursorCameraTick);

}  // namespace detip::native::cursor
