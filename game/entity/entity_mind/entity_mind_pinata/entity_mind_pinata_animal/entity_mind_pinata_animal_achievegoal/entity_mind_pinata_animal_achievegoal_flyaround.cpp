// entity_mind_pinata_animal_achievegoal_flyaround, native: the animal mind's fly around goal: its runtime checks, the
// steering that wanders, avoids what is ahead and keeps to the fly region, the height stick and the antenna and sphere
// tests.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_flyaround.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/ml/ml_angle.h"
#include "game/scene/scene_obj.h"
#include "game/stats/stats.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;
using FlyRuntime = actor::actorMindGoal_FlyAround_Runtime_s;
using FenceMonitor = actor::actorMindGoal_FlyAround_Runtime_s::BirdProofFenceContactMonitor_s;

// The fly tuning the game can edit (0x82BD4888): the immunity after a bird proof fence contact, how long recent
// contacts count, and how many recent contacts start the landing goal. The retail values.
struct FlyTuning_s {
  float fenceImmunitySeconds;
  float fenceWindowSeconds;
  uint32_t maxRecentContacts;
};

FlyTuning_s& FlyTuning() {
  static FlyTuning_s tuning{std::bit_cast<float>(0x3E99999Au), 4.0f, 10u};  // 0.3, 4, 10
  return tuning;
}

// The surfaces the sphere tests hit: the solid ones, and the floor when asked.
constexpr uint32_t kSurfaceSolid = 0x8000;
constexpr uint32_t kSurfaceFloor = 0x8;
constexpr uint32_t kSphereMask = 6;
constexpr uint32_t kAntennaMask = 0x8006;

// The bird proof fence's tags (supportPinataTag_e 986 and 987).
constexpr int32_t kTagBirdProofFence = 986;

constexpr int32_t kTagFastFlyer = 385;  // its speed counts 1.8 times for the circling test

constexpr float kTwoFifths = std::bit_cast<float>(0x3ECCCCCDu);          // 0.4, at 0x820C9F6C
constexpr float kOneAndSevenTenths = std::bit_cast<float>(0x3FD9999Au);  // 1.7, at 0x82161718
constexpr float kOnePointEight = std::bit_cast<float>(0x3FE66666u);      // 1.8, at 0x82161874
constexpr float kRadiusScale = std::bit_cast<float>(0x3F8CCCCDu);        // 1.1, at 0x8212E10C
constexpr float kSpeedScale = std::bit_cast<float>(0x3FB6DB6Eu);         // 1 / 0.7, at 0x82161A14
constexpr float kPiOver6 = std::bit_cast<float>(0x3F060A92u);            // 0x821613CC
constexpr float kMinusPiOver6 = std::bit_cast<float>(0xBF060A92u);       // 0x8216148C
constexpr float kPiOver8 = std::bit_cast<float>(0x3EC90FDBu);            // 0x82161504
constexpr float kPiOver10 = std::bit_cast<float>(0x3EA0D97Cu);           // 0x82161A10
constexpr float kOneDegree = std::bit_cast<float>(0x3C8EFA35u);          // 0x821611E0
constexpr float kTurnRateScale = std::bit_cast<float>(0x3FA6ADBAu);      // 0x82161A20
constexpr float kTurnRateSlope = std::bit_cast<float>(0x3FD351CFu);      // 0x82161A1C
constexpr float kTurnRateMin = std::bit_cast<float>(0x3EB2B8C3u);        // 0x82161A18
constexpr float kNoHit = std::bit_cast<float>(0x7F7FFFFFu);              // FLT_MAX, at 0x82161304
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0
constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0

// An avatar added to a locked hit workspace's ignore list.
void Ignore(scene::sceneObjHitWorkspace_s* hit, avatar::avatarInst_s* avatar) {
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hit->ignoreList)) = avatar;
}

// meGetHeightStick(actor, unused, runtime, position, wantedHeight, unused, stick, reactionTime): the vertical stick
// that takes the flyer to wantedHeight (the part of the beta's fly around tick the retail build moved out): nothing
// within the height tolerance, else the gap a hundredth at a time, from 0.1 up to the (at least 0.1) maximum stick,
// doubled below a height of 20; then eased from the last stick by at most the vertical acceleration and kept within
// -1 and 1. stick gets (0, the stick).
void meGetHeightStick([[maybe_unused]] avatar::avatarInst_s* actor, [[maybe_unused]] uint32_t unused4, FlyRuntime* runtime, const ml::mlVec* position, float wantedHeight, [[maybe_unused]] float unused2, float* stick, float reactionTime) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common;
  const float gap = wantedHeight - position->y;
  const float tolerance = common.heightTolerance;
  const float size = std::fabs(gap);
  float wanted = 0.0f;
  if (!(size < tolerance)) {
    const float sign = gap >= 0.0f ? 1.0f : -1.0f;
    common.maxStickY = std::max(0.1f, common.maxStickY);
    const float scaled = size * 0.01f;
    const float clipped = std::min(std::max(0.1f, scaled), common.maxStickY);
    wanted = clipped * sign;
    if (position->y < 20.0f) {
      wanted *= 2.0f;
    }
  }
  const float acceleration = common.vertAccel * reactionTime;
  const float last = common.lastStickY;
  const float before = common.lastStickY2;
  stick[0] = 0.0f;
  common.lastStickY2 = last;
  const float step = acceleration * reactionTime;
  const float change = wanted - last;
  const float trend = last - before;
  const float push = change - trend;
  const float back = -step;
  const float eased = std::min(std::max(back, push), step);
  const float moved = (eased + trend) + last;
  const float result = std::min(std::max(-1.0f, moved), 1.0f);
  common.lastStickY = result;
  stick[1] = result;
}
DETIP_NATIVE(sub_8238FEA8, meGetHeightStick);

// meGetOverrideStick(runtime, mind, position, unused, yaw, desiredY): the yaw a fly around of type 1 to 3 steers by,
// overriding the wandering: to the mind's destination (type 1, which also forgets the fly region and sets desiredY to
// the destination's height), toward the target avatar (2) or away from it (3). 1 when it overrides, else 0.
uint32_t meGetOverrideStick(FlyRuntime* runtime, entityMindPinataAnimalInst_s* mind, const ml::mlVec* position, [[maybe_unused]] uint32_t unused, float* yaw, float* desiredY) {
  ml::mlVec low{};
  ml::mlVec high{};
  const int32_t type = runtime->type;
  if (type == 1) {
    runtime->flyRegion = 0;
    const ml::mlVec* destination = Destination(mind);
    high = *destination - *position;
    ml::mlVecGetYaw(&high, yaw);
    *desiredY = destination->y;
    return 1;
  }
  if (type == 2) {
    avatar::avatarPosGet(mind->targetAvatar, &high);
    low = high - *position;
    ml::mlVecGetYaw(&low, yaw);
    return 1;
  }
  if (type == 3) {
    avatar::avatarPosGet(mind->targetAvatar, &low);
    high = *position - low;
    ml::mlVecGetYaw(&high, yaw);
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_823906F0, meGetOverrideStick);

// meTestSphere(avatar, from, yaw, pitch, radius, length, ignoreFloor, hit): whether a sphere of radius at the end of an
// antenna of length from `from`, along the avatar's yaw and half its pitch plus `pitch`, hits anything static (the
// volumes first, then the solid surfaces, the floor among them when ignoreFloor is set). The retail build leaves the
// yaw argument unused.
uint32_t meTestSphere(avatar::avatarInst_s* avatar, const ml::mlVec* from, [[maybe_unused]] float yaw, float pitch, float radius, float length, uint32_t ignoreFloor, scene::sceneObjHitWorkspace_s* hit) {
  ml::mlRot_s rotation{};
  ml::mlVec end{};
  avatar::avatarRotGetPYR(avatar, &rotation);
  const float rotPitch = rotation.p;
  const float rotYaw = rotation.y;
  end = {};
  ml::mlVecFromPitchYawRad(&end, rotPitch * 0.5f + pitch, rotYaw, length);
  end += *from;
  if (scene::sceneObjHitTestStaticSphereVol(hit, &end, radius, kSphereMask) != 0) {
    return 1;
  }
  const uint32_t surfaces = (ignoreFloor != 0 ? kSurfaceFloor : 0u) | kSurfaceSolid;
  return scene::sceneObjHitTestStaticSphere(hit, &end, radius, kSphereMask, surfaces) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_823911B0, meTestSphere);

// meTestAntenna(avatar, from, yawOffset, pitchOffset, radius, length, distance, ignoreFloor, hit, fenceHit): whether
// an antenna from `from` (along the avatar's yaw plus yawOffset and half its pitch plus pitchOffset) touches anything:
// a sphere at its root (distance 0), else a sphere moved along it (distance to the hit), else distance FLT_MAX and 0.
// A decoy hit at the root is ignored and the antenna tested again. A hit on a bird proof fence (tag 986 or 987) sets
// *fenceHit.
int32_t meTestAntenna(avatar::avatarInst_s* avatar, const ml::mlVec* from, float yawOffset, float pitchOffset, float radius, float length, float* distance, uint32_t ignoreFloor, scene::sceneObjHitWorkspace_s* hit, uint32_t* fenceHit) {
  ml::mlVec end{};
  ml::mlRot_s rotation{};
  const uint32_t floorSurface = ignoreFloor != 0 ? kSurfaceFloor : 0u;
  avatar::avatarRotGetPYR(avatar, &rotation);
  const float yaw = rotation.y + yawOffset;
  end = {};
  ml::mlVecFromPitchYawRad(&end, rotation.p * 0.5f + pitchOffset, yaw, length);
  end += *from;
  int32_t touched = 0;
  if (scene::sceneObjHitTestStaticSphereVol(hit, from, radius, kAntennaMask) != 0) {
    avatar::avatarInst_s* first = hit->contacts[0].avatar;
    if (support::supportPinataObjIsDecoy(first) != 0) {
      Ignore(hit, first);
      return meTestAntenna(avatar, from, yawOffset, pitchOffset, radius, length, distance, ignoreFloor, hit, fenceHit);
    }
    *distance = 0.0f;
    touched = 1;
  } else if (scene::sceneObjHitTestStaticSphere(hit, from, radius, kAntennaMask, floorSurface) != 0) {
    *distance = 0.0f;
    touched = 1;
  } else if (scene::sceneObjHitTestMovingSphereVol(hit, from, &end, radius, kAntennaMask) != 0) {
    touched = 1;
    *distance = Distance(*from, end);
  } else if (scene::sceneObjHitTestMovingSphere(hit, from, &end, radius, kAntennaMask, floorSurface) != 0) {
    touched = 1;
    *distance = Distance(*from, end);
  } else {
    *distance = kNoHit;
  }
  if (*fenceHit == 0 && touched != 0) {
    const int32_t count = hit->numContacts;
    for (int32_t index = 0; index < count; ++index) {
      const int32_t tag = hit->contacts[index].avatar->_pinata.tag;
      if (tag >= kTagBirdProofFence && tag <= kTagBirdProofFence + 1) {
        *fenceHit = 1;
        break;
      }
    }
  }
  return touched;
}
DETIP_NATIVE(sub_82390EF8, meTestAntenna);

// The avoid mode after the three antennae (left, right, ahead): a free flyer starts turning away from the side that
// hit, sharply when both did, and settles back once the way is clear; one boxed in (or turned five times round) loops
// back.
void meUpdateAvoidMode(FlyRuntime* runtime, avatar::avatarInst_s* actor, int32_t left, int32_t right, int32_t ahead) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common;
  const int32_t mode = common.collisionAvoidance;
  bool boxedIn = false;
  if (mode == 2 && left == 0 && ahead != 0 && right != 0) {
    common.collisionAvoidance = 1;
  } else {
    if ((mode == 1 || mode == 3) && right == 0 && ahead != 0) {
      common.collisionAvoidance = left == 0 ? 0 : 2;
    } else if (left == 0 && right == 0) {
      common.collisionAvoidance = 0;
    }
    boxedIn = left != 0 && right != 0 && ahead != 0;
  }
  if (boxedIn || Body(actor)->pinataBody.turnCounter >= 5) {
    const float step = actor->_timer.secs;
    common.stuckTimer += step;
    common.collisionAvoidance = 4;
    return;
  }
  const float loopLeft = common.stuckTimer - actor->_timer.secs * 2.0f;
  common.stuckTimer = std::max(loopLeft, 0.0f);
}

// meAvoidCollisions(fence, runtime, actor, position, rotation, speed, yawOut, towardsDestination): three antennae
// (left and right at a speed dependent angle, and straight ahead three quarters as long) test what the flyer would hit,
// and the avoid mode picks the yaw: away from a side, a sharp quarter turn, or a loop back; with something ahead, two
// spheres above and below the flyer pick the wanted height. The fence contact timers count down, and a bird proof fence
// hit while they are idle counts a contact. Returns whether the flyer is steering (0 to wander).
int32_t meAvoidCollisions(FenceMonitor* fence, FlyRuntime* runtime, avatar::avatarInst_s* actor, const ml::mlVec* position, const ml::mlRot_s* rotation, float speed, float* yawOut, uint32_t towardsDestination) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common;
  uint32_t fenceHit = 0;
  float leftDistance = 0.0f;
  float rightDistance = 0.0f;
  float aheadDistance = 0.0f;
  ml::mlVec sphereFrom{};
  const float radius = common.radius;
  float swerve = 0.0f;
  float nearness = 0.0f;
  // The antennae's angle: pi/4 at low speed down to pi/8 at speed.
  const float angleRaw = ml::kQuarterPi - (speed - 0.1f) * kSpeedScale * kPiOver8;
  float angle = angleRaw;
  if (angleRaw < kPiOver8) {
    angle = kPiOver8;
  } else if (angleRaw > ml::kQuarterPi) {
    angle = ml::kQuarterPi;
  }
  // Their length: half the radius at low speed up to six radii at speed.
  const float shortest = radius * 0.5f;
  const float longest = radius * 6.0f;
  float length = shortest + (speed - 0.3f) * kSpeedScale * (longest - shortest);
  if (longest > shortest) {
    if (length > longest) {
      length = longest;
    } else if (length < shortest) {
      length = shortest;
    }
  } else {
    if (length < longest) {
      length = longest;
    } else if (length > shortest) {
      length = shortest;
    }
  }
  const float floor = FlightFloor(Body(actor));
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&actor->scene->objhit);
  Ignore(hit, actor);
  ds::dsList_s* contacts = actor->_deflect.ignoreList;
  if (contacts != nullptr) {
    const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(contacts->top.get());
    for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(contacts->base.get()); entry < end; ++entry) {
      Ignore(hit, *entry);
    }
  }
  auto antenna = [&](float yaw, float antennaLength, float* distance) {
    return meTestAntenna(actor, position, yaw, 0.0f, radius, antennaLength, distance, towardsDestination, hit, &fenceHit);
  };
  const int32_t left = antenna(angle, length, &leftDistance);
  const int32_t right = antenna(-angle, length, &rightDistance);
  const int32_t ahead = antenna(0.0f, length * 0.75f, &aheadDistance);
  if (common.collisionAvoidance == 0) {
    if (left != 0) {
      common.collisionAvoidance = right != 0 ? 3 : 2;
    } else if (right != 0) {
      common.collisionAvoidance = 1;
    }
  }
  if (common.collisionAvoidance != 0) {
    if (ahead != 0 && (left != 0 || right != 0)) {
      swerve = ml::kHalfPi;
    } else {
      nearness = std::min(leftDistance, rightDistance) / length;
      swerve = ml::mlMap(nearness, 0.5f, 1.0f, ml::kHalfPi, kPiOver6);
    }
    meUpdateAvoidMode(runtime, actor, left, right, ahead);
  }
  int32_t result = 0;
  const float yaw = rotation->y;
  switch (static_cast<uint32_t>(common.collisionAvoidance)) {
    case 0:
      *yawOut = yaw;
      break;
    case 1:
      *yawOut = swerve + yaw;
      result = 1;
      break;
    case 2:
      *yawOut = yaw - swerve;
      result = 1;
      break;
    case 3:
      *yawOut = yaw + ml::kHalfPi;
      result = 1;
      break;
    case 4: {
      const float loop = ml::angle::ModPI(ml::kHalfPi - common.stuckTimer * kPiOver10);
      *yawOut = loop + yaw;
      result = 1;
      break;
    }
    default:
      // Retail quirk: the hit workspace stays locked and the fence timers are not stepped.
      return 0;
  }
  if (result != 0 && nearness < 0.3f) {
    common.lastYaw = *yawOut;
  }
  if (ahead != 0) {
    // Retail quirk: without stats the most height is read from guest address 1008; natively the stats must be there.
    stats::statsActorCommon_s* stats = ActorStats(actor);
    const float reach = radius * 2.0f;
    sphereFrom = {position->x, position->y + radius, position->z};
    if (meTestSphere(actor, &sphereFrom, 0.0f, kMinusPiOver6, radius, reach, towardsDestination, hit) == 0) {
      const float above = position->y - floor;
      common.desiredHeight = reach * 2.0f + above;
      if (common.collisionAvoidance != 4 && left != 0 && right != 0) {
        const float straight = rotation->y;
        *yawOut = straight;
        common.lastYaw = straight;
      }
    } else {
      sphereFrom = {position->x, position->y - radius, position->z};
      if (meTestSphere(actor, &sphereFrom, 0.0f, kPiOver6, radius, reach, towardsDestination, hit) == 0) {
        const float above = position->y - floor;
        common.desiredHeight = above - reach * 2.0f;
      }
    }
    const float most = FlyAroundStats(stats)->maxHeight;
    common.desiredHeight = std::min(std::max(5.0f, common.desiredHeight), most);
    result = 1;
  }
  CountDown(fence->immunityTimer, actor->_timer.secs);
  if (std::bit_cast<uint32_t>(fence->windowOfOpportunityTimer) != 0) {
    CountDown(fence->windowOfOpportunityTimer, actor->_timer.secs);
    if (fence->windowOfOpportunityTimer == 0.0f) {
      fence->windowOfOpportunityTimer = 0.0f;
      fence->immunityTimer = 0.0f;
      fence->recentContactsCount = 0;
    }
  }
  if (!(fence->immunityTimer > 0.0f) && fenceHit != 0 && (left != 0 || right != 0 || ahead != 0)) {
    ++fence->recentContactsCount;
    fence->immunityTimer = FlyTuning().fenceImmunitySeconds;
    if (!(fence->windowOfOpportunityTimer > 0.0f)) {
      fence->windowOfOpportunityTimer = FlyTuning().fenceWindowSeconds;
    }
  }
  scene::sceneObjHitUnlock(hit);
  return result;
}
DETIP_NATIVE(sub_82390848, meAvoidCollisions);

// meCheckInGarden(runtime, actor, position, yaw, yawOut, height): whether the flyer may wander where it is: 1 while it
// stays in its fly region (by the region kind; a point four cruise heights ahead counts too), else 0 with yawOut
// turned towards the region's closest boundary point (or the origin), the stick length at least 0.3 and the wanted
// height kept within 0 and 100.
int32_t meCheckInGarden(FlyRuntime* runtime, avatar::avatarInst_s* actor, const ml::mlVec* position, float yaw, float* yawOut, float* height) {
  static const ml::mlVec kOrigin{};  // a zero vector (0x820EB760)
  ml::mlVec ahead{};
  ml::mlVec closest{};
  ml::mlVec toward{};
  ahead = {};
  const float distance = runtime->_common.radius * 4.0f;
  closest = {};
  ml::mlVecMeAddYawDist(&ahead, yaw, distance);
  ahead += *position;
  auto contains = [&](uint32_t kind) { return garden::gardenRegionContainsPosition(GardenRegions(actor), position, kind) != 0; };
  auto closestTo = [&](uint32_t kind, const ml::mlVec* from) { return garden::gardenRegionGetClosestBoundaryPoint(GardenRegions(actor), kind, from, &closest, 1u) != 0; };
  const ml::mlVec* goal = nullptr;
  switch (static_cast<uint32_t>(runtime->flyRegion)) {
    case 0:
    case 1:
      if (runtime->type == 4) {
        if (contains(2) || closestTo(2, position)) {
          return 1;
        }
        goal = &closest;
      } else {
        if (contains(1)) {
          return 1;
        }
        goal = &kOrigin;
      }
      break;
    case 2:
      if (contains(3)) {
        goal = closestTo(3, &ahead) ? &closest : &ahead;
      }
      if (contains(2)) {
        if (goal == nullptr) {
          return 1;
        }
        break;
      }
      goal = closestTo(2, &ahead) ? &ahead : &closest;
      break;
    case 3:
      if (contains(3)) {
        return 1;
      }
      goal = closestTo(3, &ahead) ? &ahead : &closest;
      break;
    default:
      return 1;
  }
  toward = *goal - *position;
  ml::mlVecGetYaw(&toward, yawOut);
  const float wanted = *height;
  runtime->_common.desiredStick = std::max(runtime->_common.desiredStick, 0.3f);
  *height = std::min(std::max(wanted, 0.0f), 100.0f);
  return 0;
}
DETIP_NATIVE(sub_82390450, meCheckInGarden);

// meSetNewTarget(mind, runtime, fly, height, position): picks the next leg of the flight from the fly stats: the time
// to the next target, the speed scale and turn time; usually a turn (kept within the turn range, steered back once past
// a quarter turn), a wanted height and speed, otherwise (for a free flight, at the stats' pause chance) a pause with no
// turn and no speed; then the ascend rate, and the time until the next target (shorter after a hard turn).
void meSetNewTarget(entityMindPinataAnimalInst_s* mind, FlyRuntime* runtime, const stats::statsActorMovementFlyAround_s* fly, float height, const ml::mlVec* position) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common;
  const float y = position->y;
  bool mayPause = true;
  const int32_t type = runtime->type;
  const float flyBase = fly->maxHeight;
  float ceiling = flyBase;
  float turnChance = fly->maxTimer;
  if (type == 1) {
    const float destinationY = Destination(mind)->y;
    ceiling = std::max(destinationY, flyBase);
  } else if (type > 1 && type <= 4) {
    mayPause = false;
  }
  common.heightTolerance = RandomUnit() * fly->maxHeightTolerance;
  const float speedPick = RandomUnit() * kOneAndSevenTenths + 0.3f;
  common.maxStickY = std::min(speedPick, 1.0f);
  float speedLimit = 0.0f;
  const float lowest = common.radius + 5.0f;
  if (mayPause && !(RandomUnit() > fly->stopHoverProb)) {
    common.speedTolerance = 0.01f;
    common.yawRate = 0.0f;
    common.desiredSpeedFrac = 0.0f;
  } else {
    // The turn: a fresh one in the stats' range, or one steering back from beyond a quarter turn.
    const float turn = common.yawRate;
    if (turn > ml::kHalfPi) {
      const float low = -fly->maxYawRate;
      const float random = RandomUnit();
      common.yawRate = low + (ml::kHalfPi - low) * random;
    } else if (turn < -ml::kHalfPi) {
      const float span = fly->maxYawRate - -ml::kHalfPi;
      const float random = RandomUnit();
      common.yawRate = span * random - ml::kHalfPi;
    } else {
      const float range = fly->maxYawRate;
      const float low = -range;
      const float random = RandomUnit();
      common.yawRate = low + (range - low) * random;
    }
    if (std::fabs(common.yawRate) > fly->maxYawRate * 0.5f) {
      turnChance = 1.0f;
    }
    // The wanted height: a step between climbing to the lowest cruise height and dropping to 1.3 times the base.
    const float climb = lowest - y;
    const float drop = fly->maxHeight * 1.3f - y;
    const float random = RandomUnit();
    const float scale = height * kTwoFifths + 0.6f;
    const float change = (climb + (drop - climb) * random) * scale;
    const float raised = common.desiredHeight + change;
    common.desiredHeight = std::min(std::max(lowest, raised), ceiling);
    // The speed: the climb speed, or the dive's share of the drop speed; then picked towards the height factor.
    float wantedSpeed = 0.0f;
    if (change > 0.0f) {
      wantedSpeed = fly->minAscentSpeed;
    } else {
      wantedSpeed = -(change / fly->maxHeight) * fly->swoopSpeedup;
    }
    if (common.desiredSpeedFrac > kTwoFifths) {
      wantedSpeed = std::max(0.2f, wantedSpeed);
    }
    if (height > 0.5f) {
      wantedSpeed = std::max(height, wantedSpeed);
    }
    speedLimit = std::min(wantedSpeed, 1.0f);
    const float spread = height - speedLimit;
    const float pickRandom = RandomUnit();
    float pick = speedLimit + pickRandom * pickRandom * spread;
    if (height > speedLimit) {
      if (pick > height) {
        pick = height;
      } else if (pick < speedLimit) {
        pick = speedLimit;
      }
    } else {
      if (pick < height) {
        pick = height;
      } else if (pick > speedLimit) {
        pick = speedLimit;
      }
    }
    common.desiredSpeedFrac = pick;
    const float rangeLow = fly->minSpeedTolerance;
    const float rangeSpan = fly->maxSpeedTolerance - rangeLow;
    const float rangeRandom = RandomUnit();
    common.speedTolerance = rangeLow + rangeSpan * rangeRandom;
  }
  const float ascendRandom = RandomUnit();
  const float ascendLow = fly->minVertAccel + speedLimit * 50.0f;
  common.vertAccel = ascendLow + (fly->maxVertAccel - ascendLow) * ascendRandom;
  const float timeRandom = RandomUnit();
  common.desiredStick = common.desiredSpeedFrac;
  common.timer = timeRandom * (turnChance - 1.0f) + 1.0f;
}
DETIP_NATIVE(sub_8238FFA0, meSetNewTarget);

}  // namespace

// entityMindActorMindTick(mind, pad): the actor mind's tick, which the pad control and pincam minds use as their own.
void entityMindActorMindTick(actor::actorMindInst_s* mind, pad::padInfo_s* pad) {
  actor::_actorMindTick(mind, pad);
}
DETIP_NATIVE(sub_8238F858, entityMindActorMindTick);

// entityMindPinataAnimalAchieveGoal_FlyAroundRuntime(mind, runtime): flying around while the body is airborne (flag
// 22; else 5, failed): 2 (done) once the goal's time is up, unless it is a landing (type 4); a circling flight (type 1)
// is done when its turning circle at the body's speed (1.8 times for tag 385) no longer fits the flight radius, and
// slows to 0.1 once it fits only the outer one; a flight after the target (types 2 and 3) fails without one. Too many
// recent fence contacts start the land immediately goal at the head (6, interrupted); else the tick runs, 1 (running).
uint32_t entityMindPinataAnimalAchieveGoal_FlyAroundRuntime(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_FlyAround_Runtime_s* runtime) {
  avatar::avatarInst_s* actor = Actor(mind);
  entityBodyPinataInst_s* body = Body(actor);
  if (PinataFlag(body, pinataactor::kFlagAirborne) == 0) {
    return 5;
  }
  if (runtime->_common.goalTimeRemaining == 0.0f && runtime->type != 4) {
    return 2;
  }
  if (runtime->type == 1) {
    const ml::mlVec* destination = Destination(mind);
    float speed = BodyAvatar(body)->scale.z * body->pinataBody.actorBody.radius;
    if (actor->_pinata.tag == kTagFastFlyer) {
      speed *= kOnePointEight;
    }
    const float circle = support::supportActorMoveCalculateRequiredTurningCircle(actor, destination, speed, 0u);
    const float sizeY = body->_turningCircle.smallestRadius;
    const float scale = BodyAvatar(body)->scale.z;
    const float sizeX = body->_turningCircle.currentRadius;
    const float outer = (sizeY * kRadiusScale + 2.0f) * scale;
    const float inner = (sizeX * kRadiusScale + 2.0f) * scale;
    const float outerRadius = std::max(2.0f, outer);
    if (circle < outerRadius) {
      return 2;
    }
    const float innerRadius = std::max(2.0f, inner);
    if (circle < innerRadius) {
      runtime->_common.desiredSpeedFrac = 0.1f;
    }
  }
  const int32_t type = runtime->type;
  if ((type == 2 || type == 3) && mind->targetAvatar == nullptr) {
    return 5;
  }
  if (static_cast<uint32_t>(runtime->_birdProofFenceContactMonitor.recentContactsCount) >= FlyTuning().maxRecentContacts) {
    actor::actorMindGoalAddToHead(&mind->mind, actor::actorMindGoalId_LandImmediately);
    return 6;
  }
  entityMindPinataAnimalFlyAround_meTick(mind, runtime);
  return 1;
}
DETIP_NATIVE(sub_8238F860, entityMindPinataAnimalAchieveGoal_FlyAroundRuntime);

// entityMindPinataAnimalFlyAround_meTick(mind, runtime): one step of flying around. The goal and target timers count
// down (a new target picked when the target's runs out), the speed eases towards the wanted one, the antennae steer
// around what is ahead (meAvoidCollisions); without anything to avoid the flyer wanders (a random turn while it is in
// its garden region, else back towards it) unless something overrides its yaw. The yaw turns towards the wanted one at
// a rate that grows with the gap, and the move and height sticks go to the actor's pad.
void entityMindPinataAnimalFlyAround_meTick(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_FlyAround_Runtime_s* runtime) {
  actor::actorMindGoal_Fly_Runtime_Common_s& common = runtime->_common;
  float move[2] = {};    // the wanted yaw, then the move stick (x, y)
  float height = 0.0f;   // the wanted height
  float heightStick[2] = {};
  ml::mlRot_s rotation{};
  ml::mlVec position{};
  uint32_t towardsDestination = 0;
  avatar::avatarInst_s* actor = Actor(mind);
  stats::statsActorCommon_s* stats = ActorStats(actor);
  entityBodyPinataInst_s* body = Body(actor);
  const float step = actor->_timer.secs;
  // Retail quirk: without stats the fly stats are read from guest address 1008; natively the stats must be there.
  const stats::statsActorMovementFlyAround_s* fly = FlyAroundStats(stats);
  const float flyHeight = body->urgency * 0.5f;
  avatar::avatarPosGet(actor, &position);
  avatar::avatarRotGetPYR(actor, &rotation);
  avatar::avatarInst_s* bodyAvatar = BodyAvatar(body);
  const float runtimeSpeed = stats::statsActorMovementGetRuntimeSpeed(&stats->movement, 3, 0u, 3u, 0.0f);
  const float scale = actor->_model.scale.z * actor->scale.z;
  const float speed = Length(bodyAvatar->velocity) / (scale * runtimeSpeed);
  CountDown(common.goalTimeRemaining, actor->_timer.secs);
  if (std::bit_cast<uint32_t>(common.timer) != 0) {
    CountDown(common.timer, actor->_timer.secs);
    if (common.timer == 0.0f) {
      meSetNewTarget(mind, runtime, fly, flyHeight, &position);
    }
  }
  switch (runtime->type) {
    case 1:
    case 4:
      towardsDestination = 1;
      break;
    case 2:
    case 3: {
      // The speed eases towards half the body's urgency, by at most half a step either way.
      const float most = actor->_timer.secs * 0.5f;
      const float current = common.desiredSpeedFrac;
      const float gap = flyHeight - current;
      const float least = -most;
      const float eased = std::min(std::max(least, gap), most);
      common.desiredSpeedFrac = eased + current;
      break;
    }
    default:
      break;
  }
  if (common.initialised == 0) {
    common.lastYaw = rotation.y;
    common.initialised = 1;
  }
  const int32_t avoiding = meAvoidCollisions(&runtime->_birdProofFenceContactMonitor, runtime, actor, &position, &rotation, speed, &move[0], towardsDestination);
  const float wantedSpeed = common.desiredSpeedFrac;
  const float band = common.speedTolerance;
  if (speed < wantedSpeed - band) {
    common.desiredStick += step;
  }
  if (speed > band + wantedSpeed) {
    common.desiredStick -= step;
  }
  const float stick = common.desiredStick;
  if (avoiding != 0) {
    common.desiredStick = std::min(std::max(0.1f, stick), kTwoFifths);
  } else {
    common.desiredStick = std::min(std::max(0.0f, stick), 1.0f);
  }
  const float floor = FlightFloor(body);
  float wanted = 0.0f;
  if (towardsDestination == 0) {
    const float cruise = common.radius + 5.0f;
    const float target = common.desiredHeight;
    wanted = std::max(target, cruise) + floor;
  } else {
    wanted = common.desiredHeight + floor;
  }
  const float most = fly->maxHeight;
  height = std::min(wanted, most);
  if (avoiding == 0) {
    const float yaw = rotation.y;
    if (meCheckInGarden(runtime, actor, &position, yaw, &move[0], &height) != 0) {
      const float random = RandomUnit();
      const float turn = common.yawRate + random * 0.6f - 0.3f;
      move[0] = yaw + turn * step;
      meGetOverrideStick(runtime, mind, &position, 0u, &move[0], &height);
    }
  }
  // The turn rate grows with the gap to the wanted yaw, from 0.35 to at most 2.
  const float wantedYaw = move[0];
  const float current = common.lastYaw;
  const float gap = std::fabs(ml::angle::ModPI(wantedYaw - current));
  const float slope = (gap - kOneDegree) * kTurnRateScale * kTurnRateSlope + kTurnRateMin;
  float rate = kTurnRateMin;
  if (slope > 2.0f) {
    rate = 2.0f;
  } else if (!(slope < kTurnRateMin)) {
    rate = slope;
  }
  const float turned = ml::mlAngleMoveTowards(current, wantedYaw, rate, step);
  const float turns = turned * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns) - kJustUnderHalf));
  const float yaw = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
  common.lastYaw = yaw;
  ml::mlVec2FromAngle(move, yaw, common.desiredStick);
  meGetHeightStick(actor, 0u, runtime, &position, height, fly->maxHeight, heightStick, step);
  float* sticks = pad::padInfoGetCurrentFrameSticks(Pad(actor));
  sticks[0] = move[0];
  sticks[1] = move[1];
  sticks[2] = heightStick[0];
  sticks[3] = heightStick[1];
}
DETIP_NATIVE(sub_8238F9D8, entityMindPinataAnimalFlyAround_meTick);

}  // namespace detip::native::entity
