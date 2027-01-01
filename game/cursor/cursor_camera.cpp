// cursor_camera, native: the main cursor's camera (cursorCamera_s): its camera avatar and target made (the target's
// creation checked against the garden budget), its limits loaded from its parameters' limits asset, the target info it
// is given (pitch, distance, height and yaw) handed to the camera avatar, the camera avatar told to watch its target
// or follow a cursor, the stick turned to move relative to the camera, and the camera reset to its default view (the
// camera half of stage 1 game/cursor/cursor_camera.cpp; its area rasterizer is cursor_area_raster.cpp).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar_types.h"
#include "game/budget/budget.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/entity/entity_pincam_types.h"
#include "game/entity/entity_strategy/entity_strategy_pincam_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_isect.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using entity::entityBodyPincamInst_s;
namespace fpu = ml::fpu;

// The default damping and watch time (-1, 0x820F5ABC), and the share of the cursor's tool opening time that damps a
// zoomed camera (0x820C9F6C).
constexpr float kDefaultDamping = -1.0f;
constexpr float kZoomToDamping = std::bit_cast<float>(0x3ECCCCCDu);  // 0.4

// The yaw wrapped into whole turns: 1 / 360 (0x821612A8), just under a half (0x821611A0) and 360 (0x821612A0).
constexpr double kDegreesToTurns = std::bit_cast<double>(0x3F66C16C16C16C17ull);
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);
constexpr double kTurnDegrees = 360.0;

// The avatar camera goal (actorMindGoalId_AvatarCamAttachedToFocalActor), whose first time flag snaps it.
constexpr uint32_t kGoalAvatarCam = 2;

// The camera's target: its tag, its spawn flags and scale, and the garden budget class it is checked as.
constexpr int32_t kTagCameraTarget = 1044;
constexpr uint32_t kSpawnFlags = 7;
constexpr float kTargetScale = std::bit_cast<float>(0x3F000000u);  // 0x820CC70C, 0.5
constexpr int32_t kTargetClass = 8;

// The height the camera avatar is first put at (0x8210A9F4).
constexpr float kCameraStartHeight = std::bit_cast<float>(0x41200000u);  // 10

// The stick turned to the camera: the pixel 100 above the cursor (0x8215C72C), the ray stretched to twice the
// cursor's distance (0x820E6F80), a quarter turn (0x82161234) and radians to degrees (0x8216170C).
constexpr float kPixelLift = std::bit_cast<float>(0x42C80000u);         // 100
constexpr float kRayStretch = std::bit_cast<float>(0x40000000u);        // 2
constexpr float kQuarterTurn = std::bit_cast<float>(0x3FC90FDBu);       // pi / 2
constexpr ml::mlVec kUp = {0.0f, 1.0f, 0.0f};                           // 0x820EB784

// The camera avatar's pincam body, read again for each store as the original does.
entityBodyPincamInst_s* Body(const cursorCamera_s* camera) {
  return entity::EntityPincamBodyOf(actor::ActorOf(camera->avatar.get())->body);
}

// An avatar flagged for net sync (its properties' bit 0) and told whether it can sync at all.
void MarkSynced(avatarInst_s* avatar) {
  avatar->objectInstance._netsync.properties |= 1u;
  avatar->objectInstance._netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(&avatar->objectInstance);
}

// The camera a cursor's view uses: its own, or for a couch cursor that of the cursor it partners.
cursorCamera_s* ViewCamera(cursorInst_s* cursor) {
  return cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
}

// The cursor's camera lock taken (counted in its hold count) and given back.
void TakeCameraLock(cursorInst_s* cursor) {
  if (cursor->locks.camera == 0) {
    const int32_t count = cursor->holdCount;
    cursor->locks.camera = 1;
    cursor->holdCount = count + 1;
  }
}

void DropCameraLock(cursorInst_s* cursor) {
  if (cursor->locks.camera != 0) {
    const int32_t count = cursor->holdCount;
    cursor->locks.camera = 0;
    cursor->holdCount = count - 1;
  }
}

// Whether a cursor that the camera follows is busy: talking, hijacked, or held by one of four more locks.
bool CursorBusy(const cursorInst_s* cursor) {
  const cursorLocks_s& locks = cursor->locks;
  return locks.talk != 0 || locks.hijacked != 0 || locks.unknown_3824 != 0 || locks.unknown_3796 != 0 || locks.unknown_3788 != 0 || locks.unknown_3792 != 0;
}

}  // namespace

// meLoadCameraLimits(camera, params): the camera's limits copied from the parameters' limits asset and handed to the
// camera avatar's body with the tend scale and rate, the camera set to the default distance, yaw (also the avatar's
// wanted yaw) and height, and the body given them and the pitch.
void meLoadCameraLimits(cursorCamera_s* camera, const cursorCameraParamsRecord_s* params) {
  const auto* data = static_cast<const cursorCameraLimits_s*>(asset::assetManOpen(params->limitsAid.c_str()));
  if (&camera->limits != data) {
    camera->limits = *data;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  camera->tendRate = params->tendRate;
  const float tendScale = params->tendScale;
  camera->tendScale = tendScale;
  Body(camera)->tendScale = tendScale;
  Body(camera)->tendRate = camera->tendRate;
  const float distanceMax = camera->limits.distanceMax;
  Body(camera)->minPitch = camera->limits.distanceMin;
  Body(camera)->maxPitch = distanceMax;
  const float yawMax = camera->limits.yawMax;
  Body(camera)->minYaw = camera->limits.yawMin;
  Body(camera)->maxYaw = yawMax;
  const float heightMax = camera->limits.heightMax;
  Body(camera)->minDistance = camera->limits.heightMin;
  Body(camera)->maxDistance = heightMax;
  Body(camera)->lowestPitch = camera->limits.distanceDefault;
  Body(camera)->keepPitch = 1;
  const float height = camera->limits.heightDefault;
  const float yaw = camera->limits.yawDefault;
  const float distance = camera->limits.distanceDefault;
  camera->distance = distance;
  camera->yaw = yaw;
  camera->height = height;
  Body(camera)->wantedPitch = distance;
  entity::entityMindPincamGoalAvatarCamSetWantedYaw(camera->avatar, camera->yaw);
  Body(camera)->wantedDistance = camera->height;
  Body(camera)->heightRange = camera->limits.pitch;
}
DETIP_NATIVE(sub_822C1600, meLoadCameraLimits);

// cursorCameraFollowCursor(follow, zoomed): the camera avatar of the main cursor's view (its own, or for a couch
// cursor that of its partner) told to follow the main cursor and the couch cursor (message 239), the couch cursor's
// tool opening time times 0.4 as its blend when zoomed, else the default. The main cursor takes the camera lock the
// first time. Returns what the camera avatar's message handler returns. The original reads the cursors from guest
// address 0 without a cursor block; callers always hand one over.
uint32_t cursorCameraFollowCursor(cursorMain_s* follow, uint32_t zoomed) {
  cursorInst_s* cursor = follow->main;
  cursorInst_s* couch = follow->couch;
  cursorCamera_s* camera = ViewCamera(cursor);
  TakeCameraLock(cursor);
  avatarInst_s* avatar = camera->avatar;
  camera->followingCursor = 1;
  const float damping = zoomed != 0 ? couch->toolOpenTime * kZoomToDamping : kDefaultDamping;
  // The message's avatar slots hold the two cursors, as the original fills them.
  entity::entityStrategyPincamMsgBlendTo_s msg;
  obj::objMsgInit(&msg.header, entity::kMsgPincamBlendTo);
  msg.blendTimer = damping;
  msg.avatar = reinterpret_cast<avatarInst_s*>(cursor);
  msg.avatar2 = reinterpret_cast<avatarInst_s*>(couch);
  return obj::objInstSendMsg(&avatar->objectInstance, &msg.header);
}
DETIP_NATIVE(sub_822C23C8, cursorCameraFollowCursor);

// cursorCameraWatchTargetWithDamping(camera): the camera avatar told to watch the camera's target (message 231) with
// damping on, at the default rate.
void cursorCameraWatchTargetWithDamping(cursorCamera_s* camera) {
  avatarInst_s* target = camera->target;
  avatarInst_s* avatar = camera->avatar;
  entity::entityStrategyPincamMsgFollow_s msg;
  obj::objMsgInit(&msg.header, entity::kMsgPincamFollow);
  msg.avatar = target;
  msg.flag = 1;
  msg.blendTimer = kDefaultDamping;
  obj::objInstSendMsg(&avatar->objectInstance, &msg.header);
}
DETIP_NATIVE(sub_822C26D0, cursorCameraWatchTargetWithDamping);

// cursorCameraSetTargetInfo(camera, pitch, distance, height, yaw, snap): each value given kept and handed to the camera
// avatar's body; the yaw wrapped into [0, 360) degrees first and handed on as the avatar's wanted yaw. With snap the
// avatar camera goal of the avatar's mind is told to snap (its first time flag set).
void cursorCameraSetTargetInfo(cursorCamera_s* camera, const float* pitch, const float* distance, const float* height, const float* yaw, uint32_t snap) {
  if (pitch != nullptr) {
    const float value = *pitch;
    camera->limits.pitch = value;
    Body(camera)->heightRange = value;
  }
  if (distance != nullptr) {
    const float value = *distance;
    camera->distance = value;
    Body(camera)->wantedPitch = value;
  }
  if (height != nullptr) {
    const float value = *height;
    camera->height = value;
    Body(camera)->wantedDistance = value;
  }
  if (yaw != nullptr) {
    const double turns = static_cast<double>(*yaw) * kDegreesToTurns;
    const double whole = static_cast<double>(static_cast<float>(fpu::ConvertToInt64(turns - kAlmostHalf)));
    const float degrees = static_cast<float>((turns - whole) * kTurnDegrees);
    camera->yaw = degrees;
    entity::entityMindPincamGoalAvatarCamSetWantedYaw(camera->avatar, degrees);
  }
  if (snap == 0) {
    return;
  }
  const actor::actorMindInst_s* mind = actor::ActorOf(camera->avatar.get())->mind;
  for (ds::dsLinkedListNode_s* node = mind->_goal.sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    auto* goal = reinterpret_cast<actor::actorMindGoal_s*>(node);
    if (static_cast<int32_t>(goal->id) == static_cast<int32_t>(kGoalAvatarCam)) {
      reinterpret_cast<actor::actorMindGoal_AvatarCamAttachedToFocalActor_s*>(goal)->extra.firstTime = 1;
      return;
    }
  }
}
DETIP_NATIVE(sub_822C2748, cursorCameraSetTargetInfo);

// meCreatePinataCameraWithTarget(camera, params): the camera's target (tag 1044, its bundles loaded meanwhile) checked
// against the garden budget and spawned in the cursor's scene, then the camera avatar of the parameters' stats made,
// given the camera, placed 10 up at the camera's start depth (its most height, not loaded yet), and made to look at the
// target. Both are flagged for net sync.
void meCreatePinataCameraWithTarget(cursorCamera_s* camera, const cursorCameraParamsRecord_s* params) {
  char statsName[kCursorAidTextSize];
  uint8_t aid[asset::kAidSize];
  asset::assetDbPackageManagerLoadUnit_s unit;
  stats::statsCommonGetStatsAidFromTag(kTagCameraTarget, statsName);
  asset::statsCommonGetStatsAidFromTag(statsName, aid);
  asset::assetDbPackageManagerInitLoadUnit(&unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, &unit, 1, 0);
  // The original inlines the space check for the target here (budget::CheckTag runs its rules). It only records: the
  // target is made either way.
  budget::CheckTag(kTagCameraTarget, kTargetClass, budget::CheckFrom::kSpaceCheck);
  camera->target = spawn::spawn_supportPinataCreateGeneralEx(camera->cursor->base.scene, nullptr, nullptr, kTagCameraTarget, 0u, kSpawnFlags, 1.0f, kTargetScale);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
  MarkSynced(camera->target);
  ml::mlVec pos = {0.0f, 0.0f, 0.0f};
  const ml::mlRot_s rot = {0.0f, 0.0f, 0.0f};
  avatarInst_s* avatar = support::supportActorCreateFromStatsTag(camera->cursor->base.scene, &pos, &rot, params->avatarAid.c_str());
  camera->avatar = avatar;
  entity::EntityPincamBodyOf(actor::ActorOf(avatar)->body)->parent = camera;
  pos.x = 0.0f;
  pos.z = camera->limits.heightMax;
  actor::actorBodyInst_s* body = actor::ActorOf(camera->avatar.get())->body;
  pos.y = kCameraStartHeight;
  actor::actorPosSet(camera->avatar, &pos);
  avatar::avatarPosGet(camera->target, &pos);
  body->_lookAt.isValid = 1;
  body->_lookAt.position = pos;
  MarkSynced(camera->avatar);
}
DETIP_NATIVE(sub_822C1750, meCreatePinataCameraWithTarget);

// cursorCameraConvertStickToCameraRelative(cursor, camera, move): the stick (x, y) turned into a move in the world.
// For the local couch cursor on screen the move follows the ground under the cursor as the camera sees it: the forward
// axis along the ray through the pixel 100 above the cursor where it meets the cursor's height, the side axis along the
// camera's yaw. Otherwise both follow the camera's yaw.
void cursorCameraConvertStickToCameraRelative(cursorInst_s* cursor, cursorCamera_s* camera, ml::mlVec2* move) {
  if (move->x == 0.0f && move->y == 0.0f) {
    return;
  }
  const cam::camMainWorkspace_s* main = cam::camMainGetWorkspace();
  ml::mlVec eye = main->dirVec;
  ml::mlVec ray = {};
  ml::mlVec delta = {};
  float cameraYaw = 0.0f;
  ml::mlVecGetYaw(&eye, &cameraYaw);
  const cursorMain_s* cursors = util::SceneCursors(cursor->base.scene);
  bool onGround = cursors != nullptr && cursors->couch != nullptr && util::IsLocal(cursors->couch);
  const ml::mlVec* pos = &cursor->position;
  if (onGround) {
    uint32_t onScreen = 0;
    support::supportCamMapPosToPixel(pos, &delta.x, &onScreen, 1);
    onGround = onScreen != 0;
  }
  if (onGround) {
    avatar::avatarPosGet(camera->avatar, &eye);
    // Native: 100 of the console's 720 rows, in the frame's rows (support_core.h, supportCamPixelsPerConsolePixel).
    delta.y = std::max(0.0f, delta.y - kPixelLift * support::supportCamPixelsPerConsolePixel());
    const float distance = Distance(*pos, eye);
    support::meGetVecThroughPixel(&delta.x, 0.0f, &eye);
    support::meGetVecThroughPixel(&delta.x, kPixelLift, &ray);
    const cam::camVirt_s* virt = main->virtCam;
    ml::mlVec offset = {0.0f, 0.0f, 0.0f};
    if (virt != nullptr) {
      offset = virt->pos;
    }
    ray -= offset;
    ml::mlVecMeNormalize(&ray);
    ml::mlVecMeSetLength(&ray, distance * kRayStretch);
    float t = 0.0f;
    if (ml::mlRayHitPlane(&kUp, pos->y, &eye, &ray, &t)) {
      delta = eye + ray * t - *pos;
      float groundYaw = 0.0f;
      ml::mlVecGetYaw(&delta, &groundYaw);
      const float forward = move->y;
      float forwardTurn = 0.0f;
      if (!(forward == 0.0f)) {
        forwardTurn = math::mathATan2(forward, 0.0f);
      }
      ray = {0.0f, 0.0f, 0.0f};
      ml::mlVecMeAddYawDist(&ray, groundYaw - kQuarterTurn + forwardTurn, std::sqrt(forward * forward));
      const float side = move->x;
      float sideTurn = 0.0f;
      if (!(side == 0.0f)) {
        sideTurn = math::mathATan2(0.0f, side);
      }
      delta = {0.0f, 0.0f, 0.0f};
      ml::mlVecMeAddYawDist(&delta, cameraYaw - kQuarterTurn + sideTurn, std::sqrt(side * side));
      *move = {delta.x + ray.x, delta.z + ray.z};
      return;
    }
  }
  const float x = move->x;
  float turn = 0.0f;
  if (!(x == 0.0f) || !(move->y == 0.0f)) {
    turn = math::mathATan2(move->y, x);
  }
  ray = {0.0f, 0.0f, 0.0f};
  const float length = std::sqrt(move->x * move->x + move->y * move->y);
  ml::mlVecMeAddYawDist(&ray, cameraYaw - kQuarterTurn + turn, length);
  *move = {ray.x, ray.z};
}
DETIP_NATIVE(sub_822C2048, cursorCameraConvertStickToCameraRelative);

// cursorCameraResetDefaultCamera(camera, a, zoomed): unless the cursor is in its menu, or busy while the camera follows
// it, the camera goes back to following its target, stops following the cursor (the cursor's camera lock given back),
// is set to look along the yaw from the cursor to the camera avatar at the default distance and pitch and a height no
// more than its default, and then either follows the scene's cursors (when there is a couch cursor) or watches its
// target (the cursor's tool opening time times 0.4 when zoomed, else the default time). Returns what the follow or the
// watch returns, 0 when neither runs (the original then leaves the camera's address, which nothing reads).
uint32_t cursorCameraResetDefaultCamera(cursorCamera_s* camera, uint32_t a, uint32_t b) {
  cursorInst_s* cursor = camera->cursor;
  bool reset = cursor->locks.menu == 0;
  if (reset && camera->followingCursor != 0 && CursorBusy(cursor)) {
    reset = false;
  }
  if (reset && camera->follow != nullptr) {
    camera->follow = camera->target;
  }
  if (camera->followingCursor != 0) {
    DropCameraLock(cursor);
    camera->followingCursor = 0;
    if (reset) {
      ml::mlVec avatarPos = {};
      avatar::avatarPosGet(camera->avatar, &avatarPos);
      const ml::mlVec* pos = &camera->cursor->position;
      const ml::mlVec toAvatar = avatarPos - *pos;
      float yaw = 0.0f;
      ml::mlVecGetYaw(&toAvatar, &yaw);
      yaw *= ml::kRadiansToDegrees;
      float height = std::min(LengthXZ(toAvatar), camera->limits.heightDefault);
      cursorCameraSetTargetInfo(camera, &camera->limits.pitch, &camera->limits.distanceDefault, &height, &yaw, 0);
    }
  }
  if (!reset) {
    return 0;
  }
  cursorInst_s* owner = camera->cursor;
  app::appScene_s* scene = owner->base.scene;
  if (scene != nullptr) {
    cursorMain_s* cursors = util::SceneCursors(scene);
    if (cursors != nullptr && cursors->couch != nullptr) {
      return cursorCameraFollowCursor(cursors, b);
    }
  }
  const float time = b != 0 ? owner->toolOpenTime * kZoomToDamping : kDefaultDamping;
  return support::supportCameronWatchAvatar(&camera->avatar->objectInstance, camera->target, 0, time);
}
DETIP_NATIVE(sub_822C24A8, cursorCameraResetDefaultCamera);

// The camera's fields as other modules' pending headers name them (native only, unmarked; the original reads and
// writes them inline).
avatarInst_s* cursorCameraGetAvatar(const cursorCamera_s* camera) {
  return camera->avatar;
}

cursorInst_s* cursorCameraGetCursor(const cursorCamera_s* camera) {
  return camera->cursor;
}

int32_t cursorCameraGetMode(const cursorCamera_s* camera) {
  return camera->free;
}

float cursorCameraGetDistance(const cursorCamera_s* camera) {
  return camera->distance;
}

float cursorCameraGetHeight(const cursorCamera_s* camera) {
  return camera->height;
}

float cursorCameraGetYaw(const cursorCamera_s* camera) {
  return camera->yaw;
}

float cursorCameraGetPitch(const cursorCamera_s* camera) {
  return camera->limits.pitch;
}

float cursorCameraGetZoom(const cursorCamera_s* camera) {
  return camera->height;
}

float cursorCameraGetDistanceDefault(const cursorCamera_s* camera) {
  return camera->limits.distanceDefault;
}

float cursorCameraGetHeightDefault(const cursorCamera_s* camera) {
  return camera->limits.heightDefault;
}

float* cursorCameraGetDistance(cursorCamera_s* camera) {
  return &camera->distance;
}

float* cursorCameraGetHeight(cursorCamera_s* camera) {
  return &camera->height;
}

float* cursorCameraGetDistanceTarget(cursorCamera_s* camera) {
  return &camera->limits.distanceMin;
}

float* cursorCameraGetDistanceRest(cursorCamera_s* camera) {
  return &camera->limits.distanceDefault;
}

float* cursorCameraGetHeightRest(cursorCamera_s* camera) {
  return &camera->limits.heightDefault;
}

float* cursorCameraGetHeightTarget(cursorCamera_s* camera) {
  return &camera->limits.heightMax;
}

float* cursorCameraGetHeightSaved(cursorCamera_s* camera) {
  return &camera->heightSaved;
}

float* cursorCameraGetViewDistance(cursorCamera_s* camera) {
  return &Body(camera)->wantedPitch;
}

float* cursorCameraGetViewHeight(cursorCamera_s* camera) {
  return &Body(camera)->wantedDistance;
}

}  // namespace detip::native::cursor
