// entity_mind_pinata_basic_achievegoal_climb, native: the climb around goal of a basic pinata mind: the pad stick turned
// towards the next node of the path the pinata climbs.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_climb.h"

#include <algorithm>
#include <cstring>

#include "game/astar/astar.h"
#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

// avatarVertexPathDirection_e
constexpr int32_t kDirectionAround = 2;
constexpr int32_t kDirectionDirected = 6;

// The pinata body flags the goal reads (their byte from the flags at +1040).
constexpr uint32_t kFlagOnPath = 5;
constexpr uint32_t kFlagInAir = 22;
constexpr uint32_t kFlagClimbing = 52;
constexpr uint32_t kFlagAtTop = 59;
constexpr uint32_t kFlagInGarden = 0x63;

constexpr int32_t kStopCountLimit = 5;
constexpr uint32_t kRegionPerimeter = 2;
constexpr uint32_t kRegionGarden = 3;
constexpr uint32_t kTransitionPopState = 75;

// Constants of the original, with their addresses.
constexpr float kDeflectLimit = 0.4f;   // 820C9F6C
constexpr float kTrappedLimit = 30.0f;  // 820E74F4
constexpr float kPauseMin = 0.2f;       // 820C92DC
constexpr float kPauseRange = 0.8f;     // 8204CCD0
constexpr float kPauseScale = 4.0f;     // 8216118C

// avatarTimerCountDown, inlined: value less step, never below zero.
float CountDown(float value, float step) {
  const float left = value - step;
  return std::max(left, 0.0f);
}

// A pause of two random factors from 0.2 to 1 times 4 seconds.
float RandomPause() {
  const float first = actor::RandomUnit();
  const float second = actor::RandomUnit();
  const float a = first * kPauseRange + kPauseMin;
  const float b = second * kPauseRange + kPauseMin;
  return (b * a) * kPauseScale;
}

// A float's word tested as the original does: any bits set (so -0 counts as running).
bool IsSet(const float& value) {
  uint32_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  return bits != 0;
}

}  // namespace

// entityMindPinataBasic_meSetTurnStick(actor, body, movement): the pad stick pointed (at full length) the way the
// path's next node lies from the actor in its own frame, while the body is on a path and the node is set.
void entityMindPinataBasic_meSetTurnStick(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, const entityBodyPinataPathMovement_s* movement) {
  entityBodyPinataPath_s* path = basic::PathTop(body);
  pad::padInfo_s* vpad = actor::ActorOf(actor)->_vpad.pad;
  if (path == nullptr || path->pathAvatar == nullptr || movement->nextNodeIdx == -1) {
    return;
  }
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  const ml::mlVec* target = &avatar::avatarVertexPathGetNodePosPtr(path->pathAvatar, movement->nextNodeIdx)->position;
  const ml::mlVec local = TransformPoint(*target - position, actor->_mtx.invBasis);
  float yaw;
  ml::mlVecGetYaw(&local, &yaw);
  float stick[2];
  ml::mlVec2FromAngle(stick, yaw, 1.0f);
  float* sticks = pad::padInfoGetCurrentFrameSticks(vpad);
  sticks[2] = stick[0];
  sticks[3] = stick[1];
}
DETIP_NATIVE(sub_8239A848, entityMindPinataBasic_meSetTurnStick);

// entityMindPinataBasicAchieveGoal_ClimbAround(mind, goal): one tick of climbing along a path in the goal's direction
// (meCheckPath, inlined, first: a body that stopped too often fails (5), a stopped one waits out its stop timer and is
// then done (2)). While it climbs (1): pushed or deflected it soon forces its way on; other pinatas close by make it
// escape toward a node or pause a random while; on a fresh node, or with none, it picks the next one, and when it has
// been trapped over 30 seconds out of sight it is warped to the nearest safe place and pops its state (6). The
// direction decides the end: up a path in the garden or at a fork it aborts as achieved (3), around a path with no node
// it stops avoiding. The next node becomes the destination and the pad stick turns to it.
uint32_t entityMindPinataBasicAchieveGoal_ClimbAround(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  auto* climb = basic::GoalAs<actor::actorMindGoal_ClimbAround_s>(goal);
  actor::actorMindGoal_ClimbAround_Runtime_s& runtime = climb->runtime;
  avatar::avatarInst_s* actor = mind->actor;
  entityBodyPinataInst_s* body = basic::MindBody(mind);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  entityBodyPinataPathMovement_s* movement = &body->_pathMovement;
  entityBodyPinataPath_s* current = basic::PathTop(body);
  const bool grounded = BodyFlag(body, kFlagInAir) == 0;

  // The next node as the destination, and the stick turned to it.
  const auto finish = [&](uint32_t result) {
    const int32_t next = movement->nextNodeIdx;
    if (next != -1) {
      const ml::mlVec* node = &avatar::avatarVertexPathGetNodePosPtr(current->pathAvatar, next)->position;
      mind->destinationPositionStack[mind->destinationPositionIndex] = *node;
    }
    entityMindPinataBasic_meSetTurnStick(actor, body, movement);
    return result;
  };

  // meCheckPath, inlined.
  uint32_t status = basic::kStatusAchieved;
  if (BodyFlag(body, kFlagClimbing) != 0 && BodyFlag(body, kFlagOnPath) == 0) {
    pinataactor::pinataactorBodyInst_s& pinataBody = body->pinataBody;
    if (pinataBody.turnCounter >= kStopCountLimit) {
      pinataBody.turnYawAccumulator = 0.0f;
      pinataBody.turnResetTimer = 0.0f;
      pinataBody.turnCounter = 0;
      status = basic::kStatusFailed;
    } else if (!IsSet(runtime.stopTimer)) {
      status = basic::kStatusProcessing;
    } else {
      const float stop = CountDown(runtime.stopTimer, actor->_timer.secs);
      runtime.stopTimer = stop;
      if (stop != 0.0f) {
        status = basic::kStatusProcessing;
      } else {
        movement->nextNodeIdx = -1;
      }
    }
  }
  movement->wantedDirection = climb->extra.direction;
  if (status != basic::kStatusProcessing) {
    return finish(status);
  }

  // Forcing on: always around or directed; otherwise once pushed or deflected for a while.
  int32_t direction = climb->extra.direction;
  int32_t desiredNode = climb->extra.desiredNode;
  bool force = false;
  bool changed = false;
  avatar::avatarVertexPathFindAndStoreInFrontAvatar(actor);
  if (direction == kDirectionAround || direction == kDirectionDirected) {
    force = true;
  } else {
    const float step = actor->_timer.secs;
    bool pushed = (actorBody->_flag.bitArray.base[1] & 0x80u) != 0;
    if (!pushed) {
      const ml::mlVec& delta = actorBody->_hit.deflection.delta;
      pushed = LengthSq(delta) > 0.0f;
    }
    const float deflect = pushed ? step * 2.0f + runtime.deflectStuckTimer : CountDown(runtime.deflectStuckTimer, step);
    runtime.deflectStuckTimer = deflect;
    if (!(deflect < kDeflectLimit)) {
      runtime.deflectStuckTimer = kDeflectLimit;
      force = true;
    }
  }
  if (movement->nextNodeIdx == current->currentNodeIdx) {
    direction = kDirectionAround;
  }

  // Other pinatas close by: escape toward the node it was given, or pause; the escape over, the direction after it.
  const int32_t oldEscape = runtime.escapeCollisionNode;
  uint32_t directed = 0;
  entityMindPinataAnimalStuckTick(EntityAnimalMindOf(mind));
  const uint32_t near = support::supportPinataActorPathCheckProximity(mind, actorBody, &runtime.escapeCollisionNode, force ? 1u : 0u, &directed);
  int32_t nodeOut = static_cast<int32_t>(directed);
  bool checkFree = true;
  if (near != 0) {
    if (nodeOut != 0) {
      desiredNode = runtime.escapeCollisionNode;
      direction = kDirectionDirected;
      changed = true;
      checkFree = false;
    } else if (movement->nextNodeIdx != -1) {
      changed = true;
      runtime.pauseCountdown = RandomPause();
      movement->nextNodeIdx = -1;
      runtime.collisionFree = 0;
      checkFree = false;
    }
  } else {
    if (oldEscape != -1) {
      direction = climb->extra.postEscapeDirection;
      climb->extra.direction = direction;
    }
    runtime.escapeCollisionNode = -1;
  }
  if (checkFree && !(movement->escapeCollisionTimeout > 0.0f)) {
    runtime.collisionFree = 1;
  }

  // A grounded pinata not yet clear of the others waits out its pause (avatarTimerCountDownNoStop, inlined).
  if (grounded && runtime.collisionFree == 0) {
    runtime.pauseCountdown -= actor->_timer.secs;
    if (runtime.pauseCountdown > 0.0f) {
      movement->nextNodeIdx = -1;
      return basic::kStatusProcessing;
    }
  }

  const int32_t next = movement->nextNodeIdx;
  if (next == -1 || next == current->currentNodeIdx || changed) {
    const uint32_t found = support::supportPinataActorPathFindAndSetNextNode(actor, movement, current, direction, desiredNode);
    if (found == 0 || changed) {
      // Trapped for over 30 seconds where nobody sees: warped to the nearest safe place in its region.
      const float trapped = actor->_timer.secs + runtime.trappedTimer;
      runtime.trappedTimer = trapped;
      if (trapped > kTrappedLimit) {
        ml::mlVec position;
        avatar::avatarPosGet(actor, &position);
        const astar::aStarData_s* aStar = scene::sceneAStarGetData(app::appSceneGetAStar(actor->scene));
        if (aStar != nullptr && astar::aStarDataPPGetClosestNodeToPosition(aStar, &position, &nodeOut) && nodeOut != -1 && (actor->_draw.visibilityFlags & 1u) == 0) {
          const uint32_t region = BodyFlag(EntityPinataBodyOf(actor::ActorOf(actor)->body.get()), kFlagInGarden) == 0 ? kRegionPerimeter : kRegionGarden;
          support::supportPinataActorGetNearestSafeInRegion(actor, &position, region, 0u, 1u);
          support::supportPinataActorPosWarp(actor, &position);
          basic::AddGoToStateGoal(mind, kTransitionPopState);
          return basic::kStatusRestart;
        }
      }
    }
    if ((found == 0 || near != 0) && runtime.collisionFree != 0) {
      runtime.collisionFree = 0;
      runtime.pauseCountdown = RandomPause();
      movement->nextNodeIdx = -1;
    }
    switch (static_cast<uint32_t>(direction)) {
      case 0:  // up: aborted as achieved at the top in the garden
        if (BodyFlag(body, kFlagAtTop) != 0 && BodyFlag(EntityPinataBodyOf(actor::ActorOf(actor)->body.get()), kFlagInGarden) != 0) {
          status = basic::kStatusAchievedAbort;
        }
        break;
      case 1:  // down
        status = basic::kStatusProcessing;
        break;
      case 2:  // around
      case 6:  // directed
        if (found == 0) {
          movement->avoidAvatar = nullptr;
        }
        status = basic::kStatusProcessing;
        break;
      case 3:  // the forks
      case 4:
        status = BodyFlag(body, kFlagAtTop) != 0 ? basic::kStatusAchievedAbort : basic::kStatusProcessing;
        break;
      case 5:  // unspecified
        status = basic::kStatusFailed;
        break;
      default:
        break;
    }
    if (changed || found == 0) {
      return finish(status);
    }
  }

  // Moving on freely: the trapped timer runs down.
  if (IsSet(runtime.trappedTimer)) {
    runtime.trappedTimer = CountDown(runtime.trappedTimer, actor->_timer.secs);
  }
  return finish(status);
}
DETIP_NATIVE(sub_8239A1F0, entityMindPinataBasicAchieveGoal_ClimbAround);

}  // namespace detip::native::entity
