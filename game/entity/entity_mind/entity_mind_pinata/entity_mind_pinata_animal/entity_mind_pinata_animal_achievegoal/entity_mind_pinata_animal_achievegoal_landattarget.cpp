// entity_mind_pinata_animal_achievegoal_landattarget, native: the animal mind's land at target goal: flying to a
// flight target and checking the way down is clear.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_landattarget.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_flyaround.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/scene/scene_obj.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_scalar.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The state transitions a landing adds to the head of the mind's goals.
constexpr const char* kNameTransitionStand = "supportPinataActorStateTransition_Stand";  // 0x820D9148
constexpr const char* kNameTransitionPerch = "supportPinataActorStateTransition_Perch";  // 0x820D8148
constexpr const char* kNameTransitionPath = "supportPinataActorStateTransition_Path";    // 0x820D7FC8
constexpr uint32_t kTransitionNameSize = 64;

// The target types (scenePinataTarget_s.type) the landing tells apart.
constexpr int32_t kTargetStand = 1;
constexpr uint32_t kTargetPerchMask = 0xCFF8;
constexpr int32_t kTargetPerchHigh = 8192;
constexpr int32_t kTargetPath = 64;
constexpr int32_t kTargetPathWait = 128;

// meGoToFlightTarget's results.
constexpr int32_t kFlightLandStand = 1;
constexpr int32_t kFlightLandPerch = 2;
constexpr int32_t kFlightLandPathWait = 3;
constexpr int32_t kFlightLandPath = 4;
constexpr int32_t kFlightNewTarget = 5;
constexpr int32_t kFlightWrongKind = 6;
constexpr int32_t kFlightUnsafe = 7;

// The land at target results.
constexpr int32_t kGoalFlying = 1;
constexpr int32_t kGoalFailed = 2;
constexpr int32_t kGoalLanding = 3;
constexpr int32_t kGoalDone = 5;

constexpr uint32_t kPointVolMask = 6;

constexpr float kNoTargetSpeed = std::bit_cast<float>(0x38D1B717u);  // 0.0001, at 0x82161404
constexpr float kNearRange = 50.0f;                                  // 0x820E74EC
constexpr float kFarSpeed = 100000000.0f;                            // 0x82161A0C
constexpr float kMapInLow = std::bit_cast<float>(0x3C23D70Au);       // 0.01, at 0x820E62A4
constexpr float kMapInHigh = 2.0f;                                   // 0x820E6F80
constexpr float kMapOutLow = std::bit_cast<float>(0x3E4CCCCDu);      // 0.2, at 0x820C92DC
constexpr float kPerchRange = 20.0f;                                 // 0x8215C718
constexpr float kStandRise = std::bit_cast<float>(0x3F333333u);      // 0.7, at 0x8204E438
constexpr float kPerchHeight = 10.0f;                                // 0x8210A9F4
constexpr float kApproachRange = 70.0f;                              // 0x821617F8
constexpr float kFlightScaleFactor = 1.5f;                           // 0x820F5AA8
constexpr float kTurnRate = std::bit_cast<float>(0x3D4CCCCDu);       // 0.05, at 0x820CC434
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);  // at 0x821612B0

// The target a handle holds.
scene::scenePinataTargetUnion_s* TargetOf(ds::dsHandleUnit_s* handle) {
  return static_cast<scene::scenePinataTargetUnion_s*>(handle->object.get());
}

// scenePinataTargetGroupHandleValidate on the body's land target, when its avatar has a scene.
void ValidateLandTarget(entityBodyPinataInst_s* body) {
  app::appScene_s* scene = BodyAvatar(body)->scene;
  if (scene != nullptr) {
    scenePinataTargetGroupHandleValidate(&scene->game->targets, &body->landTarget);
  }
}

// A state transition goal added to the head of the mind's goals, with its name.
void AddTransition(entityMindPinataAnimalInst_s* mind, const char* name) {
  auto* goal = As<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(&mind->mind, actor::actorMindGoalId_GoToStateUsingButtons));
  libcmt::strncpy_s(goal->extra.transitionDb, kTransitionNameSize, name, kTransitionNameSize - 1);
}

// An avatar added to a locked hit workspace's ignore list.
void Ignore(scene::sceneObjHitWorkspace_s* hit, avatar::avatarInst_s* avatar) {
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hit->ignoreList)) = avatar;
}

// meCheckLandingVectorIsClear(actor, target, position): whether the way from position to the flight target is clear:
// a moving point test against the scene's volumes with the actor, what it expects to touch (its deflect ignore list and
// its body's anticipated contacts), and the target's owner ignored (sceneObjHitLock, the ignore list and
// sceneObjHitUnlock, inlined). Retail quirk: a null target reads from low guest memory; natively it must be set.
uint32_t meCheckLandingVectorIsClear(avatar::avatarInst_s* actor, ds::dsHandleUnit_s* target, const ml::mlVec* position) {
  const scene::scenePinataTargetUnion_s* flightTarget = TargetOf(target);
  ml::mlVec targetPos{};
  targetPos = flightTarget->target.pos;
  avatar::avatarInst_s* owner = flightTarget->target.owner;
  app::appScene_s* scene = actor->scene;
  entityBodyPinataInst_s* body = Body(actor);
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&scene->objhit);
  Ignore(hit, actor);
  ds::dsList_s* anticipated = actor->_deflect.ignoreList;
  if (anticipated != nullptr) {
    const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(anticipated->top.get());
    for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(anticipated->base.get()); entry < end; ++entry) {
      Ignore(hit, *entry);
    }
  }
  const ds::dsList2_s& bodyContacts = body->_deflect.anticipatedContacts;
  const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(bodyContacts.top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(bodyContacts.base.get()); entry < end; ++entry) {
    Ignore(hit, *entry);
  }
  if (owner != nullptr) {
    Ignore(hit, owner);
  }
  const int32_t hits = scene::sceneObjHitTestMovingPointVol(hit, position, &targetPos, kPointVolMask);
  scene::sceneObjHitUnlock(hit);
  return hits == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82392578, meCheckLandingVectorIsClear);

// meGoToFlightTarget(actor, extra, runtime): sets the flight towards the body's land target up in the runtime (speed,
// height, turn rate and yaw speed) and says what comes next: 5 to pick a new target (it is gone, taken or blocked), 7
// when its spot is not safe to stand on, 1 to land standing, 2 to perch, 3 or 4 to land and path, 6 for a target of
// another kind, 0 to keep flying. The body's land target is set to it (or cleared) on every way out but 7.
int32_t meGoToFlightTarget(avatar::avatarInst_s* actor, actor::actorMindGoal_LandAtTarget_Extra_s* extra, actor::actorMindGoal_LandAtTarget_Runtime_s* runtime) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common._common;
  float distance = 0.0f;
  float inRange = 1.0f;
  float dot = 0.0f;
  float targetYaw = 0.0f;
  scene::scenePinataTargetHandle_s handleLocal{};
  ml::mlVec forward{};
  ml::mlVec position{};
  ml::mlRot_s rotation{};
  ml::mlVec direction{};
  int32_t result = 0;
  entityBodyPinataInst_s* body = Body(actor);
  // Retail quirk: an actor without stats reads its target flags from guest address 940; natively the stats must be
  // there.
  const int32_t targetFlags = ActorStats(actor)->movement.db.fly.pathSize;
  avatar::avatarPosGet(actor, &position);
  avatar::avatarRotGetPYR(actor, &rotation);
  forward = {};
  const float yaw = rotation.y;
  ml::mlVecMeAddYawDist(&forward, yaw, 1.0f);
  const entityBodyPinataInst_s* flightBody = Body(actor);
  const float flightScale = BodyAvatar(flightBody)->scale.z * flightBody->pinataBody.actorBody.radius;
  const float floor = FlightFloor(body);
  ValidateLandTarget(body);
  ds::dsHandleUnit_s* handle = body->landTarget;
  bool available = false;
  if (handle != nullptr) {
    const scene::scenePinataTargetUnion_s* target = TargetOf(handle);
    available = target != nullptr && scene::scenePinataTargetIsAvailableEx(target, targetFlags) != 0;
    if (available && meCheckLandingVectorIsClear(actor, handle, &position) == 0) {
      available = false;
    }
  }
  if (!available) {
    handle = nullptr;
    result = kFlightNewTarget;
  } else {
    handleLocal = handle;
    const bool hasInfo = support::supportPinataFlightTargetGetTargetInfo(actor, &handleLocal, &position, &forward, &direction, &dot, &distance, &inRange) != 0;
    if (!hasInfo || distance < 0.0f) {
      common.timer = kNoTargetSpeed;
      handle = nullptr;
      result = kFlightNewTarget;
    } else {
      const ml::mlVec& targetPos = TargetOf(handle)->target.pos;
      const float rise = position.y - targetPos.y;
      common.desiredSpeedFrac = inRange * 0.5f;
      common.desiredStick = 0.5f;
      common.vertAccel = kNearRange;
      common.timer = kFarSpeed;
      common.maxStickY = 1.0f;
      if (distance > 0.0f) {
        common.maxStickY = ml::mlMap(std::fabs(rise) / distance, kMapInLow, kMapInHigh, kMapOutLow, 1.0f);
      }
      ml::mlVecGetYaw(&direction, &targetYaw);
      const scene::scenePinataTargetUnion_s* target = TargetOf(handle);
      const bool standTarget = target->target.type == kTargetStand && extra->noLand == 0;
      const uint32_t kindFlags = static_cast<uint32_t>(target->target.type) & kTargetPerchMask;
      if (standTarget) {
        if (support::supportPinataAStarIsWpSafeForActorX(actor, &targetPos, 0u) == 0) {
          return kFlightUnsafe;
        }
        const float landHeight = ActorStats(actor)->movement.runTime.fly.landingHeight + targetPos.y;
        if (distance == 0.0f && dot > kStandRise && position.y - landHeight < 0.0f) {
          result = kFlightLandStand;
        }
        if (distance < kNearRange) {
          common.desiredHeight = (landHeight - 0.1f) - floor;
        }
      } else {
        if (!(distance > kPerchRange) && std::fabs(rise - kPerchHeight) < kNearRange) {
          handleLocal = handle;
          scene::scenePinataTargetPathPush(&body->pinataBody.actorBody, &handleLocal);
          const scene::scenePinataTargetUnion_s* landing = TargetOf(handle);
          if (kindFlags == 0) {
            result = (landing->target.type == kTargetPerchHigh ? 1 : 0) + kFlightLandPerch;
          } else if (landing->target.type == kTargetPath) {
            result = kFlightLandPath;
          } else {
            result = landing->target.type == kTargetPathWait ? kFlightLandPathWait : kFlightWrongKind;
          }
        }
        if (distance < kApproachRange) {
          const float above = targetPos.y - floor;
          common.desiredSpeedFrac = 0.1f;
          common.desiredHeight = above + kPerchHeight;
        }
      }
      if (!(distance < kNearRange)) {
        const float above = targetPos.y - floor;
        const float cruise = flightScale * kFlightScaleFactor + kPerchRange + above;
        common.desiredHeight = std::max(cruise, flightScale);
      }
      const float step = actor->_timer.secs;
      common.heightTolerance = kTurnRate;
      if (step == 0.0f) {
        common.yawRate = 0.0f;
      } else {
        // The turn to the target's yaw, wrapped to the nearest turn (fctid rounds), per second of the step.
        const float turns = (targetYaw - yaw) * ml::kInverseTwoPi;
        const float whole = static_cast<float>(fpu::ConvertToInt64(turns));
        const float wrapped = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
        common.yawRate = wrapped / step;
      }
    }
  }
  handleLocal = handle;
  entityBodyPinataSetLandTarget(body, &handleLocal);
  return result;
}
DETIP_NATIVE(sub_82392128, meGoToFlightTarget);

}  // namespace

// entityMindPinataAnimalAchieveGoal_LandAtTarget(mind, extra, runtime): flies the animal to its land target and lands
// it. The runtime's time out counts down by the step, and at 0 (or without a target) the goal is done (5). On the
// first call the flight is set up (meGoToFlightTarget) and its answer taken: a landing adds its state transition
// (stand, perch or path) and returns 3, a new target is generated, a target of the wrong kind fails the goal (2).
// Otherwise the fly around runtime flies it on (5 when it is done, 1 while it flies).
int32_t entityMindPinataAnimalAchieveGoal_LandAtTarget(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_LandAtTarget_Extra_s* extra, actor::actorMindGoal_LandAtTarget_Runtime_s* runtime) {
  actor::actorMindGoal_FlyAround_Runtime_s& flyAround = runtime->_common;
  avatar::avatarInst_s* actor = Actor(mind);
  entityBodyPinataInst_s* body = Body(actor);
  CountDown(runtime->timeOutTimer, actor->_timer.secs);
  if (!(runtime->timeOutTimer > 0.0f)) {
    return kGoalDone;
  }
  ValidateLandTarget(body);
  ds::dsHandleUnit_s* handle = body->landTarget;
  if (handle == nullptr) {
    return kGoalDone;
  }
  ml::mlVec position{};
  avatar::avatarPosGet(TargetOf(handle)->target.owner, &position);
  const int32_t region = flyAround.flyRegion;
  if (region != 0 && garden::gardenRegionContainsPositionMutuallyExclusive(Garden(actor), static_cast<uint32_t>(region), &position) == 0) {
    flyAround.flyRegion = 0;
  }
  if (flyAround._common.goalTimeRemaining == 0.0f) {
    flyAround.type = extra->noLand != 0 ? 1 : 4;
    const int32_t flight = meGoToFlightTarget(actor, extra, runtime);
    ValidateLandTarget(body);
    ds::dsHandleUnit_s* landTarget = body->landTarget;
    scene::scenePinataTargetHandle_s handleLocal{};
    if (landTarget != nullptr) {
      handleLocal = landTarget;
      scene::scenePinataTargetPathPush(&body->pinataBody.actorBody, &handleLocal);
    }
    switch (flight) {
      case kFlightLandStand:
        AddTransition(mind, kNameTransitionStand);
        return kGoalLanding;
      case kFlightLandPerch:
        AddTransition(mind, kNameTransitionPerch);
        return kGoalLanding;
      case kFlightLandPathWait: {
        auto* wait = As<actor::actorMindGoal_ClimbAround_s>(actor::actorMindGoalAddToHead(&mind->mind, actor::actorMindGoalId_ClimbAround));
        wait->extra.stopMinTime = 0.0f;
        wait->extra.direction = 0;
        wait->extra.stopMaxTime = 0.0f;
        wait->extra.postEscapeDirection = 0;
        AddTransition(mind, kNameTransitionPath);
        return kGoalLanding;
      }
      case kFlightLandPath:
        AddTransition(mind, kNameTransitionPath);
        return kGoalLanding;
      case kFlightNewTarget:
        handleLocal = extra->handle;
        // IDA (0x823920D4): the filter type is the region (r5) and the angle tolerance the radius (f1).
        support::supportPinataActorMindGoalAdd_GenerateLandTarget(&mind->mind, extra->filterType, &handleLocal, 1u, extra->cosAngleTolerance);
        break;
      case kFlightWrongKind:
        return kGoalFailed;
      case kFlightUnsafe:
        return kGoalDone;
      default:
        break;
    }
  }
  return entityMindPinataAnimalAchieveGoal_FlyAroundRuntime(mind, &flyAround) == static_cast<uint32_t>(kGoalDone) ? kGoalDone : kGoalFlying;
}
DETIP_NATIVE(sub_82391E48, entityMindPinataAnimalAchieveGoal_LandAtTarget);

}  // namespace detip::native::entity
