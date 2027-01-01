// entity_mind_pinata_animal_achievegoal_walktodest, native: the animal mind's walk to destination goal: the pad is
// driven along an A* route to the mind's destination, with the animal's own A* overlay cost lifted while it plans.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_walktodest.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The pinata body flags that stop a walk: +0x444, +0x415 and the airborne one (+0x426).
constexpr uint32_t kFlagBusy = pinataactor::kFlagUseOldFloor;
constexpr uint32_t kFlagMustTakeOff = 5;

constexpr int32_t kStuckGivenUp = 3;  // the stuck test's mode once the animal has given up

constexpr float kRadiusScale = std::bit_cast<float>(0x3F8CCCCDu);  // 1.1 (8212E10C)
constexpr float kMinRadius = 2.0f;                                 // 820E6F80
constexpr float kStickKeep = std::bit_cast<float>(0x3F333333u);    // 0.7 (8204E438)
constexpr float kStickTake = std::bit_cast<float>(0x3E99999Au);    // 0.3 (8210AA10)
constexpr float kLiftZone = -1.0f;                                 // 820F5ABC

constexpr uint32_t kWalkArrived = 1;
constexpr uint32_t kGoalSucceeded = 2;
constexpr uint32_t kGoalFailed = 5;

// The mind's A* overlay nodes given `cost` more on its scene's A* map (supportPinataAStarDoExclusionZoneLine; the
// three words between are what the original leaves there, unused).
void ExclusionZone(entityMindPinataAnimalInst_s* mind, float cost) {
  const entityMindPinataAnimalIMapAStarOverlay_s& overlay = mind->_imap.aStarOverlay;
  support::supportPinataAStarDoExclusionZoneLine(Actor(overlay.mindAnimal.get())->scene, overlay.extraCostNodeList, 0u, 0u, 0u, cost);
}

bool HasExclusionZone(const entityMindPinataAnimalInst_s* mind) {
  return mind->_imap.aStarOverlay.mindAnimal != nullptr && mind->_imap.aStarOverlay.extraCostNodeList != nullptr;
}

}  // namespace

// entityMindPinataAnimalAchieveGoal_WalkToDest(mind, goal): unless body flag 52, 5 or 22 is set (5, failed), the pad
// is driven to the mind's destination (supportPinataActorMindInputGenerateWalkToPointXZ, the arrival radii from the
// body's turning circle, at least 2) with the animal's overlay cost taken off the map around it, and the stick eased:
// 0.3 of the new stick, 0.7 of the previous one. A walk that reports a blocked route fails; one that arrives is
// checked against the stuck state and supportActorMindMoveShouldAbortWalkToDestination: 2 when the abort check sets
// its flag, 5 when the animal has given up, else the walk's status.
uint32_t entityMindPinataAnimalAchieveGoal_WalkToDest(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_WalkToDestination_s* goal) {
  avatar::avatarInst_s* actor = Actor(mind);
  entityBodyPinataInst_s* body = Body(actor);
  pad::padInfo_s* pad = Pad(actor);
  if (PinataFlag(body, kFlagBusy) != 0 || PinataFlag(body, kFlagMustTakeOff) != 0 || PinataFlag(body, pinataactor::kFlagAirborne) != 0) {
    return kGoalFailed;
  }
  uint32_t blocked = 0;
  if (HasExclusionZone(mind)) {
    ExclusionZone(mind, mind->_imap.aStarOverlay.extraCostScale);
  }
  const float sizeX = body->_turningCircle.currentRadius;
  const float sizeY = body->_turningCircle.smallestRadius;
  const float scale = BodyAvatar(body)->scale.z;
  const float outer = (sizeX * kRadiusScale + kMinRadius) * scale;
  const float inner = (sizeY * kRadiusScale + kMinRadius) * scale;
  // The original also passes four node query words the walk never reads (it uses the default query); a is 1.
  const uint32_t status = support::supportPinataActorMindInputGenerateWalkToPointXZ(&mind->mind, pad, Destination(mind), std::max(kMinRadius, outer), std::max(kMinRadius, inner), goal->extra.walkTo.distThreshold, goal->extra.walkTo.distBeforeDecel, goal->runtime.walkTo.fracTopSpeed, 1u, &blocked, 0u);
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
  if (HasExclusionZone(mind)) {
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
  // The walk's runtime keeps the distance walked in trouble in the word after its top speed fraction.
  float* abort = reinterpret_cast<float*>(goal->runtime.walkTo.unknown_04);
  if (support::supportActorMindMoveShouldAbortWalkToDestination(&mind->mind, Destination(mind), abort, &blocked) == 0) {
    return status;
  }
  return blocked != 0 ? kGoalSucceeded : kGoalFailed;
}
DETIP_NATIVE(sub_82393938, entityMindPinataAnimalAchieveGoal_WalkToDest);

}  // namespace detip::native::entity
