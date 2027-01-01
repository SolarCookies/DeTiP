// entity_mind_pinata_animal_achievegoal_walktodestsurfaceaware, native: the animal mind's surface aware walk to
// destination goal: the walk to destination goal that opens and closes gates on its way, reacts to the surface it
// walks onto (water, for one) with scripts of its own, and can plan its route as if no other actor were there.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_walktodestsurfaceaware.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"
#include "game/scene/scene_region.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The pinata body flags that stop a walk (+0x444, +0x415 and the airborne one, +0x426) and the one that has the walk
// watch for a preferred surface rather than a reluctant one (+0x46E).
constexpr uint32_t kFlagBusy = pinataactor::kFlagUseOldFloor;
constexpr uint32_t kFlagMustTakeOff = 5;
constexpr uint32_t kFlagWatchPreferred = 94;

constexpr uint32_t kModeResident = 2;  // the avatar's tag class of a pinata living in the garden
constexpr int32_t kStuckGivenUp = 3;   // the stuck test's mode once the animal has given up

constexpr const char* kNameOpenGate = "openGate";    // 0x8212F630
constexpr const char* kNameCloseGate = "closeGate";  // 0x8212F63C

constexpr float kRadiusScale = std::bit_cast<float>(0x3F8CCCCDu);  // 1.1 (8212E10C)
constexpr float kMinRadius = 2.0f;                                 // 820E6F80
constexpr float kStickKeep = std::bit_cast<float>(0x3F333333u);    // 0.7 (8204E438)
constexpr float kStickTake = std::bit_cast<float>(0x3E99999Au);    // 0.3 (8210AA10)
constexpr float kLiftZone = -1.0f;                                 // 820F5ABC
constexpr float kStuckGiveUp = 8.0f;                               // 82152408: seconds stuck before giving up
constexpr float kGoalGiveUp = 600.0f;                              // 82161920: seconds before the walk gives up

constexpr uint32_t kHappyEventSurface = 5;
constexpr uint32_t kHappyEventPriority = 32000;
constexpr uint32_t kWalkArrived = 1;
constexpr uint32_t kGoalSucceeded = 2;
constexpr uint32_t kGoalFailed = 5;
constexpr uint32_t kGoalInterrupted = 7;  // a script was pushed in front of the goal

// The mind's A* overlay nodes given `cost` more on its scene's A* map (supportPinataAStarDoExclusionZoneLine; the
// three words between are what the original leaves there, unused).
void ExclusionZone(entityMindPinataAnimalInst_s* mind, float cost) {
  const entityMindPinataAnimalIMapAStarOverlay_s& overlay = mind->_imap.aStarOverlay;
  support::supportPinataAStarDoExclusionZoneLine(Actor(overlay.mindAnimal.get())->scene, overlay.extraCostNodeList, 0u, 0u, 0u, cost);
}

bool HasExclusionZone(const entityMindPinataAnimalInst_s* mind) {
  return mind->_imap.aStarOverlay.mindAnimal != nullptr && mind->_imap.aStarOverlay.extraCostNodeList != nullptr;
}

// A script pushed in front of the goal (actorMindScriptPush): whether it was.
bool PushScript(entityMindPinataAnimalInst_s* mind, const char* name) {
  return actor::actorMindScriptPush(&mind->mind, name) != 0;
}

// The actor an actor list node belongs to (the node is the first field of the actor's own part).
avatar::avatarInst_s* ActorOfListNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - kActorPartOffset);
}

}  // namespace

// entityMindPinataAnimalAchieveGoal_WalkToDestSurfaceAware(mind, goal): the walk to destination goal with more to it.
// It fails (5) for body flags 52, 5 and 22 and, unless told to ignore it, for a destination not safe for the animal. A
// gate the route opens or closes, or the surface the animal walks onto, pushes a script in front of it (7). The walk
// itself is the plain goal's (the animal's overlay cost lifted for a pinata not resident, the stick eased 0.3 a
// frame), its route planned as if no other actor were there when the goal asks. An arrived walk also gives up once the
// abort check says so, once it was stuck more than 8 seconds or after 600 seconds: 2 when the abort check sets its
// flag, else 5.
uint32_t entityMindPinataAnimalAchieveGoal_WalkToDestSurfaceAware(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_WalkToDestinationSurfaceAware_s* goal) {
  avatar::avatarInst_s* actor = Actor(mind);
  const actor::actorMindGoal_WalkToDestinationSurfaceAware_Extra_s& extra = goal->extra;
  const uint32_t ignoreActors = extra.ignoreActorOccupancy;
  entityBodyPinataInst_s* body = Body(actor);
  pad::padInfo_s* pad = Pad(actor);
  app::appScene_s* scene = actor->scene;
  if (PinataFlag(body, kFlagBusy) != 0 || PinataFlag(body, kFlagMustTakeOff) != 0 || PinataFlag(body, pinataactor::kFlagAirborne) != 0) {
    return kGoalFailed;
  }
  uint32_t blocked = 0;
  ml::mlVec destination = *Destination(mind);
  if (extra.walkTo.ignoreUnsafeDest == 0 && support::supportPinataAStarIsWpSafeForActorX(actor, &destination, 0u) == 0) {
    return kGoalFailed;
  }
  if (mind->_gates.mustPushOpenScript != 0) {
    mind->_gates.mustPushOpenScript = 0;
    if (PushScript(mind, kNameOpenGate)) {
      return kGoalInterrupted;
    }
  } else if (mind->_gates.mustPushCloseScript != 0) {
    mind->_gates.mustPushCloseScript = 0;
    if (PushScript(mind, kNameCloseGate)) {
      return kGoalInterrupted;
    }
  }
  // The runtime's first word has the walk react to the surface walked onto: a reluctant one (with an unhappy event
  // for a player directed walk) pushes the reluctant surface script, or a preferred one the preferred surface script
  // while the body asks for that.
  if (goal->runtime.tiptoeOnReluctantSurfaces != 0) {
    if (PinataFlag(body, kFlagWatchPreferred) != 0) {
      if (support::supportPinataActorIsOnSurfaceWithPreference(actor, 0u) != 0 && PushScript(mind, extra.preferredSurfaceScript)) {
        return kGoalInterrupted;
      }
    } else if (support::supportPinataActorIsOnSurfaceWithPreference(actor, 1u) != 0) {
      if (extra.isPlayerDirected != 0) {
        entityBodyPinataAddHappyMeterEvent(body, &body->_happyMeter, kHappyEventSurface, kHappyEventPriority);
      }
      if (PushScript(mind, extra.reluctantSurfaceScript)) {
        return kGoalInterrupted;
      }
    }
  }
  if (actor->_pinata.tagClass != kModeResident && HasExclusionZone(mind)) {
    ExclusionZone(mind, mind->_imap.aStarOverlay.extraCostScale);
  }
  scene::scenePathObject_s* pathObject = scene->aStar.data != nullptr ? actor->_pathObject.pathObject.get() : nullptr;
  if (ignoreActors != 0) {
    for (ds::dsLinkedListNode_s* node = scene->obj.actorListSentinel.nextPtr; node != nullptr;) {
      ds::dsLinkedListNode_s* next = node->nextPtr;
      actor::actorInstAStarUnregister(ActorOfListNode(node));
      node = next;
    }
    // Retail quirk: without an A* map the path object is null and is read through address 0.
    scene::scenePathObjectAStarRegister(pathObject);
  }
  const float sizeX = body->_turningCircle.currentRadius;
  const float sizeY = body->_turningCircle.smallestRadius;
  const avatar::avatarInst_s* bodyActor = BodyAvatar(body);
  const float scale = bodyActor->scale.z;
  const float outer = (sizeX * kRadiusScale + kMinRadius) * scale;
  const float inner = (sizeY * kRadiusScale + kMinRadius) * scale;
  // The original also passes four node query words the walk never reads (it uses the default query); a is the goal's failIfDestinationOccupied.
  const uint32_t status = support::supportPinataActorMindInputGenerateWalkToPointXZ(&mind->mind, pad, &destination, std::max(kMinRadius, outer), std::max(kMinRadius, inner), extra.walkTo.distThreshold, extra.walkTo.distBeforeDecel, goal->runtime.walkTo.fracTopSpeed, extra.failIfDestinationOccupied, &blocked, 0u);
  if (ignoreActors != 0) {
    support::supportPinataAStarAllActorsAffectAStar(scene, 1u);
    scene::scenePathObjectAStarUnregister(pathObject);
  }
  // Frame rate fix: the original keeps 0.7 of the previous stick each frame, so above 30 fps the animal followed its
  // route's turns sooner. Kept per console frame over the frame's seconds instead.
  const bool timed = platform::FrameRateFixesEnabled();
  const float keep = timed ? platform::FrameRateKeepOver(kStickKeep, platform::FrameRateFrameSeconds()) : kStickKeep;
  const float take = timed ? 1.0f - keep : kStickTake;
  ml::mlV2_s& previous = goal->runtime.walkTo.previousStick;
  float* stick = pad::padInfoGetCurrentFrameSticks(pad);
  const float lastX = previous.x * keep;
  const float lastY = previous.y * keep;
  const float x = lastX + stick[0] * take;
  previous.x = x;
  const float y = lastY + stick[1] * take;
  previous.y = y;
  stick[0] = x;
  stick[1] = y;
  if (actor->_pinata.tagClass != kModeResident && HasExclusionZone(mind)) {
    ExclusionZone(mind, mind->_imap.aStarOverlay.extraCostScale * kLiftZone);
  }
  if (blocked != 0) {
    return kGoalFailed;
  }
  if (status != kWalkArrived) {
    return status;
  }
  entityMindPinataAnimalStuckTick(mind);
  if (mind->_stuck.mode == kStuckGivenUp) {
    return kGoalFailed;
  }
  // The walk's runtime keeps the time spent stuck in the word after its top speed fraction.
  float* abort = reinterpret_cast<float*>(goal->runtime.walkTo.unknown_04);
  if (support::supportActorMindMoveShouldAbortWalkToDestination(&mind->mind, Destination(mind), abort, &blocked) == 0) {
    if (!(*abort > kStuckGiveUp) && goal->_goal.time <= kGoalGiveUp) {
      return status;
    }
  }
  return blocked != 0 ? kGoalSucceeded : kGoalFailed;
}
DETIP_NATIVE(sub_82393D08, entityMindPinataAnimalAchieveGoal_WalkToDestSurfaceAware);

}  // namespace detip::native::entity
