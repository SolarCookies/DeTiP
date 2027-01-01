// entity_mind_pinata_basic_achievegoal_takeoff, native: the take off goal of a basic pinata mind: getting off a perch or
// a path first, then up into the air.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_takeoff.h"

#include <algorithm>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kTransitionFly = 32;
constexpr uint32_t kTransitionFlyQuick = 33;
constexpr uint32_t kTransitionPath = 63;
constexpr int32_t kPathDirectionDown = 1;

// The pinata body flags the goal reads (their byte from the flags at +1040).
constexpr uint32_t kFlagOnPath = 0x05;
constexpr uint32_t kFlagFlying = 0x12;
constexpr uint32_t kFlagPerched = 0x43;
constexpr uint32_t kFlagUseAltSpeed = 0x70;  // the fastest walk speed comes from the stats' player controlled run maximum

constexpr uint32_t kRegionGarden = 3;
constexpr int32_t kMaxAttempts = 3;
constexpr uint32_t kZoneTakeOff = 32;

// Constants of the original, with their addresses.
constexpr float kRunwayExtra = 10.0f;  // 8210A9F4
constexpr float kSpeedScale = 3.0f;    // 8212B3DC
constexpr float kRadiusMargin = 5.0f;  // 820E6E90
constexpr float kZoneWidth = 5.0f;     // 820E6E90
constexpr float kWalkSpeed = 2.0f;     // 820E6F80

// The stats of an actor (its juice's stats unit, guest +0xAD0 of the actor), null without.
const stats::statsCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  const stats::statsManagerUnit_s* unit = pinataactor::PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The take off's walk to a clearer spot: the nearest unoccupied place in the garden region within reach (three times
// the fastest walk speed, at least the stand radius plus 5, past the runway), walked to on a surface aware walk, the
// place set as the destination (7); 1 when there is none.
uint32_t WalkToClearerSpot(actor::actorMindInst_s* mind, avatar::avatarInst_s* actor, app::appScene_s* scene, float runway, ml::mlVec* position, ml::mlVec* spot) {
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  avatar::avatarInst_s* owner = actorBody->actor;
  const stats::statsCommon_s* ownerStats = ActorStats(owner);
  const float speedScale = stats::statsCommonGetRunDefaultSpeed(ownerStats);
  float speed = body->currentSpeeds.walk.runAnimSpeedMax;
  if (BodyFlag(body, kFlagUseAltSpeed) != 0) {
    speed = stats::statsCommonGetPlayerWalkRunAnimSpeedMax(ownerStats);
  }
  const float standRadius = owner->scale.z * actorBody->radius;
  avatar::avatarPosGet(actor, position);

  // gardenRegionGetSceneRegion, inlined: the garden region of the actor's garden.
  const ds::dsList2_s* regions = scene::sceneRegionWorkspaceGetRegionList(app::appSceneGetRegionWorkspace(garden::gardenMainGetScene(pinataactor::PinataActorOf(actor)->juice.garden)));
  astar::aStarInst_s* source = scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject);
  const scene::sceneRegion_s* region = nullptr;
  for (const uint8_t* entry = regions->base, *end = regions->top; entry < end; entry += regions->blockSize) {
    const auto* candidate = reinterpret_cast<const scene::sceneRegion_s*>(entry);
    if (scene::sceneRegionGetRegionId(candidate) == kRegionGarden) {
      region = candidate;
      break;
    }
  }
  const float space = support::supportPinataActorGetStandSpaceForFreeSpace(actor);
  const float fastest = speed * speedScale;
  const float reach = fastest * kSpeedScale;
  const float minimum = standRadius + kRadiusMargin;
  const float searchRadius = std::max(minimum, reach);
  if (scene::sceneAStarGetUnoccupiedCylinderWithinRadiusSource(app::appSceneGetAStar(scene), nullptr, position, 0.0f, searchRadius + runway, standRadius + runway, region, nullptr, spot, 0u, 0u, space, &source->surfaces, 0, 0) == 0) {
    return basic::kStatusProcessing;
  }
  support::supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(mind, 0u, 1u, kWalkSpeed);
  auto* destination = basic::GoalAs<actor::actorMindGoal_SetDestinationToPoint_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_SetDestinationToPoint));
  destination->extra.targetPosition = *spot;
  return basic::kStatusPushedGoals;
}

}  // namespace

// entityMindPinataBasicInitialiseGoal_TakeOff(mind, goal): the goal's runtime cleared; a perched pinata first takes the
// quick fly transition, climbs down and goes back to its path, one on a path takes the fly transition, and both wait to
// be flying (supportPinataActorMindGoalAdd_GoToStateX and _ClimbAroundX, inlined). Otherwise ready (2).
uint32_t entityMindPinataBasicInitialiseGoal_TakeOff(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  auto* takeOff = basic::GoalAs<actor::actorMindGoal_TakeOff_s>(goal);
  entityBodyPinataInst_s* body = basic::MindBody(mind);
  takeOff->runtime.attempts = 0;
  takeOff->runtime.waitForFlying = 0;
  takeOff->runtime.runwayOccupied = 0;
  if (BodyFlag(body, kFlagPerched) != 0) {
    basic::AddGoToStateGoal(mind, kTransitionFlyQuick);
    auto* climb = basic::GoalAs<actor::actorMindGoal_ClimbAround_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_ClimbAround));
    climb->extra.stopMinTime = 0.0f;
    climb->extra.direction = kPathDirectionDown;
    climb->extra.stopMaxTime = 0.0f;
    climb->extra.postEscapeDirection = kPathDirectionDown;
    basic::AddGoToStateGoal(mind, kTransitionPath);
    takeOff->runtime.waitForFlying = 1;
    return basic::kStatusPushedGoals;
  }
  if (BodyFlag(body, kFlagOnPath) != 0) {
    basic::AddGoToStateGoal(mind, kTransitionFly);
    takeOff->runtime.waitForFlying = 1;
    return basic::kStatusPushedGoals;
  }
  return basic::kStatusAchieved;
}
DETIP_NATIVE(sub_8239B128, entityMindPinataBasicInitialiseGoal_TakeOff);

// entityMindPinataBasicAchieveGoal_TakeOff(mind, goal): done (2) once flying; after waiting for a take off the goal runs
// again (1). Otherwise it looks for a clear runway ahead (the stats' take off distance plus 10, turning up to 20 times):
// found, the fly transition (quick when asked) is pushed, the animal turns to the runway when it had to turn, and the
// runway's A* nodes are kept out of other paths (7). With no runway after three tries it takes off where it stands (7);
// before that it walks to a clearer spot.
uint32_t entityMindPinataBasicAchieveGoal_TakeOff(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  auto* takeOff = basic::GoalAs<actor::actorMindGoal_TakeOff_s>(goal);
  avatar::avatarInst_s* actor = mind->actor;
  if (BodyFlag(EntityPinataBodyOf(actor::ActorOf(actor)->body.get()), kFlagFlying) != 0) {
    return basic::kStatusAchieved;
  }
  if (takeOff->runtime.waitForFlying != 0) {
    takeOff->runtime.waitForFlying = 0;
    return basic::kStatusProcessing;
  }
  const float runway = stats::statsCommonGetFlyTakeOffDistance(ActorStats(actor)) + kRunwayExtra;
  ml::mlVec position;
  ml::mlRot_s rotation;
  avatar::avatarPosGet(actor, &position);
  avatar::avatarRotGetPYR(actor, &rotation);
  const float yaw = rotation.y;
  app::appScene_s* scene = actor->scene;
  float angle = yaw;
  ml::mlVec runwayEnd;
  // The original also leaves 20 (the search's own try count) in r5; the search never reads it.
  if (support::supportAStarGetUnoccupiedLineFromPoint(scene, &position, &angle, &runwayEnd, runway) == 0) {
    const int32_t attempts = takeOff->runtime.attempts;
    if (attempts >= kMaxAttempts) {
      takeOff->runtime.waitForFlying = 1;
      basic::AddGoToStateGoal(mind, kTransitionFlyQuick);
      return basic::kStatusPushedGoals;
    }
    takeOff->runtime.attempts = attempts + 1;
    ml::mlVec searchPosition;
    return WalkToClearerSpot(mind, actor, scene, runway, &searchPosition, &runwayEnd);
  }
  const uint32_t transition = takeOff->extra.getFlyingQuick != 0 ? kTransitionFlyQuick : kTransitionFly;
  basic::AddGoToStateGoal(mind, transition);
  if (!(yaw == angle)) {
    support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &runwayEnd, 1u);
  }
  takeOff->runtime.waitForFlying = 1;
  takeOff->runtime.runwayOccupied = 1;
  if (takeOff->runtime.storedExclusionLine == nullptr) {
    astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabNodesLine(app::appSceneGetAStar(scene), &position, &runwayEnd);
    if (nodes != nullptr) {
      // The words 1 and 32 the original passes in r5 and r6 are never read; the width is the cost.
      support::supportPinataAStarDoExclusionZoneLine(scene, nodes, 1u, kZoneTakeOff, 0u, kZoneWidth);
    }
    takeOff->runtime.storedExclusionLine = nodes;
  }
  return basic::kStatusPushedGoals;
}
DETIP_NATIVE(sub_8239AD78, entityMindPinataBasicAchieveGoal_TakeOff);

}  // namespace detip::native::entity
