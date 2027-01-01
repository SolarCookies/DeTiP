// entity_mind_pinata_basic_achievegoal_landimmediately, native: the land immediately goal: the pad stick pulled down
// towards the floor below, or a quick stand once the pinata is near it.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_landimmediately.h"

#include <algorithm>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"
#include "game/scene/scene_obj_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kFlagFlying = 0x16;     // the pinata body flag of a body in the air
constexpr uint32_t kHitWater = 2;          // the body's last hit result is the water test's
constexpr uint32_t kTransitionStandQuick = 99;
constexpr uint32_t kSurfaceGround = 2;
constexpr float kLandHeight = 2.0f;        // 0x820E6F80
constexpr float kStickPerUnit = 0.01f;     // 0x820E62A4

}  // namespace

// entityMindPinataBasicAchieveGoal_LandImmediately(mind, goal): a flying pinata finds the floor below it (the body's
// floor, else a static sphere test, the water's level when that is higher); near it (or on a hit that stops it, actor
// body flag 21) and not on ground it may stand on, it stands quick; otherwise the pad stick pulls it down by a
// hundredth of the height, clipped to [-1, 1]. A body not in the air is done (2).
uint32_t entityMindPinataBasicAchieveGoal_LandImmediately(actor::actorMindInst_s* mind, [[maybe_unused]] actor::actorMindGoal_s* goal) {
  avatar::avatarInst_s* actor = mind->actor;
  entityBodyPinataInst_s* body = basic::MindBody(mind);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  pad::padInfo_s* vpad = actor::ActorOf(actor)->_vpad.pad;
  if (BodyFlag(body, kFlagFlying) == 0) {
    return basic::kStatusAchieved;
  }
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  const float radius = actorBody->actor->scale.z * actorBody->radius;
  float floor;
  if (actorBody->_hit.hitResults[0].result.isValid != 0) {
    floor = actorBody->_hit.hitResults[0].result.point.y;
  } else {
    scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(actor->scene));
    const int32_t found = scene::sceneObjHitTestStaticSphere(hit, &position, radius, 0xFFFFFFFFu, 0u);
    floor = found != 0 ? position.y : 0.0f;
    scene::sceneObjHitUnlock(hit);
  }
  if (actorBody->_hit.hitResults[kHitWater].result.isValid != 0) {
    const float water = actorBody->_hit.hitResults[kHitWater].result.point.y;
    floor = std::max(water, floor);
  }
  const float height = position.y;
  if (height < floor + kLandHeight || (actorBody->_flag.bitArray.base[2] & 0x20) != 0) {
    if (support::supportPinataActorIsOnSurfaceWithPreference(actor, kSurfaceGround) == 0) {
      basic::AddGoToStateGoal(mind, kTransitionStandQuick);
      return basic::kStatusPushedGoals;
    }
  }
  float* sticks = pad::padInfoGetCurrentFrameSticks(vpad);
  const float pull = (floor - height) * kStickPerUnit;
  sticks[2] = 0.0f;
  sticks[3] = std::min(std::max(-1.0f, pull), 1.0f);
  return basic::kStatusProcessing;
}
DETIP_NATIVE(sub_8239ABB0, entityMindPinataBasicAchieveGoal_LandImmediately);

}  // namespace detip::native::entity
