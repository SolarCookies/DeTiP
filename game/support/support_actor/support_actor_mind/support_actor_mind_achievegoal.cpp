// support_actor_mind_achievegoal, native: goals achieved through the support code: an instance made from a stats tag at
// a position, and the walk to a point.

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_support.h"

namespace detip::native::support {

namespace {

constexpr float kWalkHeight = 2.5f;   // 0x820E75DC (0x820E75D4 +8): added to the goal's distance threshold

// The goal status of each walk result (0x820E75D4 +6724): no walk needed is achieved (2), a walk runs (1), no A* graph
// fails (5).
constexpr uint32_t kWalkResultStatus[] = {2, 1, 5};
constexpr uint32_t kStatusRunning = 1;
constexpr uint32_t kStatusStop = 2;

}  // namespace

// supportActorCreateFromStatsTag(scene, pos, rot, tag): the instance the tag's stats asset describes, made in the scene
// at pos with rot and a scale of 1; null when the tag is not an asset tag or its parameters do not open.
avatar::avatarInst_s* supportActorCreateFromStatsTag(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, const char* tag) {
  if (!actor::IsAid(tag)) {
    return nullptr;
  }
  uint8_t aid[obj::kAidSize] = {};
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(aid);
  if (params == nullptr) {
    return nullptr;
  }
  auto* avatarParams = reinterpret_cast<avatar::avatarParams_s*>(params);
  avatarParams->position = *pos;
  avatarParams->rotation = *rot;
  params->scene = scene;
  avatarParams->scale = 1.0f;
  avatarParams->markerUniqueId = 0;
  avatarParams->markerChildId = 0;
  obj::objInst_s* inst = obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
  return actor::AsAvatar(inst);
}
DETIP_NATIVE(sub_82285C78, supportActorCreateFromStatsTag);

// supportActorMindAchieveGoalWalkToPoint(mind, goal, pad): the walk to the goal's point. A body that reads its input
// generates its walk (the goal status of the result); a walk that is running (or a held body) stops when
// supportActorMindMoveShouldAbortWalkToDestination says so (status 2).
uint32_t supportActorMindAchieveGoalWalkToPoint(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal, pad::padInfo_s* pad) {
  auto* walk = reinterpret_cast<actor::actorMindGoal_WalkToPoint_s*>(goal);
  avatar::avatarInst_s* avatar = mind->actor;
  const actor::actorBodyInst_s* body = core::BodyOf(avatar);
  const float share = walk->extra.walkTo.distThreshold + kWalkHeight;
  const float tolerance = walk->runtime.walkTo.fracTopSpeed;
  const float speed = walk->extra.walkTo.distBeforeDecel;
  float distance = 0.0f;
  uint32_t reason = 0;
  uint32_t status = kStatusRunning;
  const actor::actorBodyInput_s& input = body->_input;
  if (input.ignoreThisFrame == 0 && input.disableCount == 0 && input.disableTimer == 0.0f) {
    uint32_t failed = 0;
    const uint32_t result = supportAvatarPathObjectInputGenerateWalkToPointXZ(avatar, pad, &walk->extra.targetPosition, share, speed, tolerance, &failed);
    status = kWalkResultStatus[result];
    if (status != kStatusRunning) {
      return status;
    }
  }
  distance = 0.0f;
  if (supportActorMindMoveShouldAbortWalkToDestination(mind, &walk->extra.targetPosition, &distance, &reason) != 0) {
    return kStatusStop;
  }
  return status;
}
DETIP_NATIVE(sub_82285D40, supportActorMindAchieveGoalWalkToPoint);

}  // namespace detip::native::support
