// entity_mind_pinata_animal_achievegoal_landanywhere, native: the animal mind's land anywhere goal: finding a safe
// place to come down and landing there.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_landanywhere.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_flyaround.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "math/math_scalar_b4.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;
using FlyRuntime = actor::actorMindGoal_FlyAround_Runtime_s;

// The pinata body's garden region flags (+0x473 and +0x474; both clear: the pinata is outside the garden), the flag a
// grounded pinata takes off with first (+0x415) and the airborne one (+0x426).
constexpr uint32_t kFlagInGarden = 99;
constexpr uint32_t kFlagInPerimeter = 100;
constexpr uint32_t kFlagMustTakeOff = 5;

// gardenRegionId_e (moved since the beta).
constexpr int32_t kRegionPerimeter = 2;
constexpr int32_t kRegionGarden = 3;

constexpr int32_t kFlyAroundTypeLand = 4;

// The state transitions a landing asks for.
constexpr const char* kTransitionStand = "supportPinataActorStateTransition_Stand";            // 0x820D9148
constexpr const char* kTransitionStandQuick = "supportPinataActorStateTransition_StandQuick";  // 0x820D91C8
constexpr uint32_t kTransitionNameSize = 64;

// The bird proof fence's tags, which block a way down.
constexpr int32_t kBlockingTagFirst = 986;
constexpr int32_t kBlockingTagLast = 987;

// Constants of the original, with their addresses.
constexpr float kMaxWaterHeight = std::bit_cast<float>(0xC03CCCCDu);      // 821611F0: -2.95
constexpr float kHeightTolerance = std::bit_cast<float>(0x3D4CCCCDu);     // 820CC434: 0.05
constexpr float kLandingDrop = std::bit_cast<float>(0x40A00000u);         // 820E6E90: 5.0
constexpr float kHeightMargin = std::bit_cast<float>(0x40000000u);        // 820E6F80: 2.0
constexpr float kHeightRate = std::bit_cast<float>(0x42200000u);          // 820E6E9C: 40.0
constexpr float kVertAccel = std::bit_cast<float>(0x42480000u);           // 820E74EC: 50.0
constexpr float kStickSpeed = std::bit_cast<float>(0x437A0000u);          // 82161734: 250.0
constexpr float kStickShare = std::bit_cast<float>(0x3DCCCCCDu);          // 8215C720: 0.1
constexpr float kLandTimer = std::bit_cast<float>(0x4CBEBC20u);           // 82161A0C: 100000000.0
constexpr float kWanderTimer = std::bit_cast<float>(0x497423F0u);         // 82161A08: 999999.0
constexpr float kWanderTimeMin = std::bit_cast<float>(0x40400000u);       // 8212B3DC: 3.0
constexpr float kWanderTimeRange = std::bit_cast<float>(0x40000000u);     // 820E6F80: 2.0
constexpr float kWanderSpeedFrac = std::bit_cast<float>(0x3F4CCCCDu);     // 8204CCD0: 0.8
constexpr float kLookAhead = std::bit_cast<float>(0x40A00000u);           // 820E6E90: 5.0
constexpr float kClipInset = 10.0f;

// mlFloatMoveTowards, inlined: value moved toward target by at most step (fsel on the gap, as the original does).
float MoveTowards(float value, float target, float step) {
  const float gap = target - value;
  const float negStep = -step;
  const float clamped = std::min(std::max(negStep, gap), step);
  return clamped + value;
}

// A state transition goal added to the head of the mind's goals, with its name.
void AddTransition(entityMindPinataAnimalInst_s* mind, const char* name) {
  auto* goal = As<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(&mind->mind, actor::actorMindGoalId_GoToStateUsingButtons));
  libcmt::strncpy_s(goal->extra.transitionDb, kTransitionNameSize, name, kTransitionNameSize - 1);
}

// meIsSafeLandPosition(actor, position, region): whether the animal may land at position: never while it is outside
// the garden (both region flags of its body clear: supportPinataActorGetGardenRegionAtPosition, inlined), and in
// region 3 (the garden) or 2 (the perimeter) only where the A* data says the waypoint is safe for it.
uint32_t meIsSafeLandPosition(avatar::avatarInst_s* actor, const ml::mlVec* position, int32_t region) {
  const entityBodyPinataInst_s* body = Body(actor);
  if (PinataFlag(body, kFlagInGarden) == 0 && PinataFlag(body, kFlagInPerimeter) == 0) {
    return 0;
  }
  if (region == kRegionGarden) {
    return support::supportPinataAStarIsWpSafeForActorX(actor, position, 0u) != 0 ? 1u : 0u;
  }
  if (region == kRegionPerimeter) {
    return support::supportPinataAStarIsWpSafeForActorX(actor, position, 1u) != 0 ? 1u : 0u;
  }
  return 1;
}
DETIP_NATIVE(sub_82391DC0, meIsSafeLandPosition);

// meCheckLandingVectorIsClear(runtime, goal, actor, position, target, radius): whether the way down to target is
// clear. The target must be a safe landing place; in a fly region the point (5 further along the heading in the
// perimeter) must be in it, and in the perimeter the way down must not cross the garden's edge into it. Every fourth
// tick (the mind's load balance key) a sphere of the radius is swept from position to target and any bird proof fence
// on the way blocks it; the ticks in between keep that answer in the goal.
uint32_t meCheckLandingVectorIsClear(FlyRuntime* runtime, actor::actorMindGoal_LandAnywhere_s* goal, avatar::avatarInst_s* actor, const ml::mlVec* position, const ml::mlVec* target, float radius) {
  ml::mlVec ahead{};
  ml::mlVec direction{};
  ml::mlVec destination = *target;
  if (meIsSafeLandPosition(actor, target, runtime->flyRegion) == 0) {
    return 0;
  }
  if (runtime->flyRegion != 0) {
    // pinataobjGetGarden, inlined: the garden of the actor's juice (its team data), null without one.
    const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
    garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
    ahead = *target;
    if (runtime->flyRegion == kRegionPerimeter) {
      avatar::avatarRotGetDirectionVectorXZ(actor, &direction);
      ahead += direction * kLookAhead;
    }
    if (garden::gardenRegionContainsPositionMutuallyExclusive(garden, static_cast<uint32_t>(runtime->flyRegion), &ahead) == 0) {
      return 0;
    }
    if (runtime->flyRegion == kRegionPerimeter) {
      // A way down that crosses the garden's edge along one axis must stay outside it along the other.
      const float halfWidth = static_cast<float>(garden::gardenMainGetHalfWidth(garden));
      const auto abs = [](float value) { return static_cast<float>(math::mathAbs(value)); };
      const auto crosses = [&](float from, float at) { return (abs(from) > halfWidth && abs(at) < halfWidth) || (abs(from) < halfWidth && abs(at) > halfWidth); };
      if (crosses(ahead.x, position->x) && (abs(ahead.z) < halfWidth || abs(position->z) < halfWidth)) {
        return 0;
      }
      if (crosses(ahead.z, position->z) && (abs(ahead.x) < halfWidth || abs(position->x) < halfWidth)) {
        return 0;
      }
    }
  }

  app::appScene_s* scene = actor->scene;
  uint32_t blocked = 0;
  const uint32_t tick = scene->game->flagsScene->timer.elapsedTicks;
  const entityMindPinataAnimalInst_s* mind = EntityAnimalMindOf(ActorOf(actor)->mind.get());
  if (((tick ^ mind->loadBalanceKey) & 3u) == 0) {
    scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&scene->objhit);
    const int32_t count = scene::sceneObjHitTestMovingSphereVolGrab(hit, position, &destination, radius);
    goal->runtime.wasBirdProofFenceInTheWay = 0;
    for (int32_t i = 0; i < count; ++i) {
      const int32_t tag = hit->contacts[i].avatar->_pinata.tag;
      if (tag >= kBlockingTagFirst && tag <= kBlockingTagLast) {
        blocked = 1;
        goal->runtime.wasBirdProofFenceInTheWay = blocked;
        break;
      }
    }
    scene::sceneObjHitUnlock(hit);
  } else {
    blocked = goal->runtime.wasBirdProofFenceInTheWay;
  }
  return blocked == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82391910, meCheckLandingVectorIsClear);

// meLandImmediate(actor, goal, runtime): whether the flyer can land straight away: the fly around becomes a landing
// (type 4, its desired height cleared), the safe floor under it must be within the stats' landing height plus 1 below
// it, and the point 5 ahead along its yaw on that floor must be in its fly region and safe on the A* data; the first
// time, the animal is made to cross reluctant surfaces, its old setting kept in the runtime.
uint32_t meLandImmediate(avatar::avatarInst_s* actor, actor::actorMindGoal_LandAnywhere_s* goal, FlyRuntime* runtime) {
  ml::mlVec floor{};
  ml::mlVec position{};
  ml::mlRot_s rotation{};
  // Retail quirk: a pinata without stats reads the height from low guest memory; natively the stats must be there.
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  runtime->type = kFlyAroundTypeLand;
  runtime->_common.desiredHeight = 0.0f;
  avatar::avatarPosGet(actor, &position);
  floor = position;
  if (scene::sceneExtentGetSafeFloorPositionFromXZ(&actor->scene->extent, &floor) == 0) {
    return 0;
  }
  const float reach = stats->movement.runTime.fly.landingHeight + floor.y;
  if (!(position.y < reach + 1.0f)) {
    return 0;
  }
  avatar::avatarRotGetPYR(actor, &rotation);
  position = {};
  ml::mlVecMeAddYawDist(&position, rotation.y, 1.0f);
  const ml::mlVec ahead = position * kLookAhead;
  floor += ahead;
  if (garden::gardenRegionContainsPositionMutuallyExclusive(Garden(actor), static_cast<uint32_t>(runtime->flyRegion), &floor) == 0) {
    return 0;
  }
  if (goal->extra.canLandOnReluctantSurface == 0) {
    entityMindPinataAnimalInst_s* mind = EntityAnimalMindOf(ActorOf(actor)->mind.get());
    goal->extra.canLandOnReluctantSurface = 1;
    const uint32_t willCross = mind->willCrossReluctantSurfaces;
    goal->runtime.wasPreparedToCrossReluctant = willCross;
    if (willCross == 0) {
      entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, 1u);
    }
  }
  return support::supportPinataAStarIsWpSafeForActorX(actor, &floor, 0u) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82391C10, meLandImmediate);

}  // namespace

// entityMindPinataAnimalAchieveGoal_LandAnywhere(mind, goal): with body flag 5 set a get flying goal goes first (7).
// Otherwise the time out runs down; an animal with flag 22 or a region flag set that the garden region clip moves
// back within 10, or one with none of them set, is warped to the nearest safe place in region 2 (2, done); a grounded
// one is done; else the landing tick or an immediate landing (once the time is out) starts a stand state goal (to
// stand, or to stand quickly) and runs (1), or the flight goes on (the fly around runtime, 1).
uint32_t entityMindPinataAnimalAchieveGoal_LandAnywhere(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_LandAnywhere_s* goal) {
  ml::mlVec position{};
  FlyRuntime* runtime = &goal->runtime._common;
  avatar::avatarInst_s* actor = Actor(mind);
  if (PinataFlag(Body(actor), kFlagMustTakeOff) != 0) {
    As<actor::actorMindGoal_GetFlying_s>(actor::actorMindGoalAddToHead(&mind->mind, actor::actorMindGoalId_GetFlying))->extra.getFlyingQuick = 0;
    return 7;
  }
  CountDown(goal->runtime.timeOutTimer, actor->_timer.secs);
  const entityBodyPinataInst_s* body = Body(actor);
  bool warp = true;
  if (PinataFlag(body, pinataactor::kFlagAirborne) != 0 || PinataFlag(body, kFlagInGarden) != 0 || PinataFlag(body, kFlagInPerimeter) != 0) {
    avatar::avatarPosGet(actor, &position);
    warp = garden::gardenRegionClipOffset(Garden(actor), 1u, &position, kClipInset) != 0;
  }
  if (warp) {
    support::supportPinataActorGetNearestSafeInRegion(actor, &position, 2u, 0u, 1u);
    support::supportPinataActorPosWarp(actor, &position);
    return 2;
  }
  if (PinataFlag(Body(actor), pinataactor::kFlagAirborne) == 0) {
    return 2;
  }
  if (entityMindPinataAnimalLandAnywhere_meTick(actor, runtime, goal) != 0) {
    AddTransition(mind, kTransitionStand);
    return 1;
  }
  if (!(goal->runtime.timeOutTimer > 0.0f) && meLandImmediate(actor, goal, runtime) != 0) {
    AddTransition(mind, kTransitionStandQuick);
    return 1;
  }
  entityMindPinataAnimalAchieveGoal_FlyAroundRuntime(mind, runtime);
  return 1;
}
DETIP_NATIVE(sub_823913D0, entityMindPinataAnimalAchieveGoal_LandAnywhere);

// entityMindPinataAnimalLandAnywhere_meTick(actor, runtime, goal): one tick of the descent. The fly around becomes a
// landing aimed at the floor the landing distance ahead (or the safe floor there, never below the highest water). With
// the way down clear the flyer steers its desired height toward just above the landing height and lands (1) once it is
// low enough over a safe place; otherwise it holds above. Whenever its timer has run out it wanders again: a new goal
// time and yaw rate drawn at random.
uint32_t entityMindPinataAnimalLandAnywhere_meTick(avatar::avatarInst_s* actor, actor::actorMindGoal_FlyAround_Runtime_s* runtime, actor::actorMindGoal_LandAnywhere_s* goal) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common;
  float floorY = 0.0f;
  ml::mlVec target{};
  ml::mlVec direction{};
  ml::mlVec position{};
  ml::mlRot_s rotation{};
  // Retail quirk: a pinata without stats reads its landing distance and height from low guest memory.
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  app::appScene_s* scene = actor->scene;
  entityBodyPinataInst_s* body = Body(actor);
  runtime->type = kFlyAroundTypeLand;
  const float radius = BodyAvatar(body)->scale.z * body->pinataBody.actorBody.radius;
  avatar::avatarPosGet(actor, &position);
  avatar::avatarRotGetPYR(actor, &rotation);

  // actorBodyFloorGetFloorY, inlined.
  floorY = BodyFloorY(Body(actor));
  direction = {};
  const float timeStep = actor->_timer.secs;
  const float landDistance = stats->movement.runTime.fly.landingDistance;
  ml::mlVecMeAddYawDist(&direction, rotation.y, 1.0f);
  target = position + direction * landDistance;
  float floor;
  if (scene::sceneAStarGetFloorY(&scene->aStar, &target, &floorY) == 0) {
    scene::sceneExtentGetSafeFloorPositionFromXZ(&scene->extent, &target);
    floor = target.y;
  } else {
    floor = floorY;
  }

  // The floor never below the highest water (diggablesurfaceInstGetMaxWaterHeight, a constant in retail).
  const float landHeight = stats->movement.runTime.fly.landingHeight;
  common.heightTolerance = kHeightTolerance;
  const float ground = std::max(floor, kMaxWaterHeight);
  const float height = landHeight + ground;
  target.y = height - kLandingDrop;
  const uint32_t clear = meCheckLandingVectorIsClear(runtime, goal, actor, &position, &target, radius);
  if (clear != 0) {
    const float maxSpeed = entityBodyPinataGetMaxFlySpeed(Body(actor));
    common.vertAccel = kVertAccel;
    common.yawRate = 0.0f;
    common.timer = kLandTimer;
    const float desired = common.desiredHeight;
    const float positionY = position.y;
    const float lowered = std::min(desired, positionY);
    common.desiredSpeedFrac = 0.5f;
    common.desiredStick = 0.5f;
    const float speed = maxSpeed + 1.0f;
    const float stickY = (kStickSpeed / speed) * kStickShare;
    common.maxStickY = std::min(stickY, 1.0f);
    common.desiredHeight = MoveTowards(lowered, (height - ground) - kHeightMargin, timeStep * kHeightRate);
    if (positionY < height + 1.0f && meIsSafeLandPosition(actor, &target, runtime->flyRegion) != 0) {
      return 1;
    }
  } else {
    const float desired = common.desiredHeight;
    common.desiredHeight = MoveTowards(desired, (height - ground) + kLandingDrop, timeStep * kHeightRate);
  }

  if (common.timer > 0.0f) {
    return 0;
  }
  common.timer = kWanderTimer;
  const float timeRandom = RandomUnit();
  common.goalTimeRemaining = timeRandom * kWanderTimeRange + kWanderTimeMin;
  const float yawRandom = RandomUnit();
  common.desiredSpeedFrac = kWanderSpeedFrac;
  common.yawRate = yawRandom * ml::kTwoPi - ml::kPi;
  return 0;
}
DETIP_NATIVE(sub_823915B0, entityMindPinataAnimalLandAnywhere_meTick);

}  // namespace detip::native::entity
