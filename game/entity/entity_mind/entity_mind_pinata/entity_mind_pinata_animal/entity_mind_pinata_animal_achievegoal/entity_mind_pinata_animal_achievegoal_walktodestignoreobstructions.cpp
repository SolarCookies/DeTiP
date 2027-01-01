// entity_mind_pinata_animal_achievegoal_walktodestignoreobstructions, native: the animal mind's walk to destination
// goal that ignores obstructions.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal/entity_mind_pinata_animal_achievegoal_walktodestignoreobstructions.h"

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_achievegoal_support.h"

namespace detip::native::entity {

namespace {

using namespace animalgoal;

// The pinata body flags that stop a walk: +0x444, +0x415 and the airborne one (+0x426).
constexpr uint32_t kFlagBusy = pinataactor::kFlagUseOldFloor;
constexpr uint32_t kFlagMustTakeOff = 5;

constexpr float kRadiusScale = std::bit_cast<float>(0x3F8CCCCDu);  // 8212E10C: 1.1
constexpr float kMinRadius = 2.0f;                                 // 820E6F80
constexpr float kStickKeep = std::bit_cast<float>(0x3F333333u);    // 0.7 (8204E438)

}  // namespace

// entityMindPinataAnimalAchieveGoal_WalkToDestIgnoreObstructions(mind, goal): unless body flag 52, 5 or 22 is set (5,
// failed), the pad is driven toward the mind's destination ignoring obstructions
// (supportPinataActorMindInputGenerateWalkToPointXZ, with the arrival radii from the body's turning circle, at least
// 2, and the goal's walk settings), and the pad's stick eased: 0.3 of the new stick, 0.7 of the goal's previous one.
// The walk's status.
uint32_t entityMindPinataAnimalAchieveGoal_WalkToDestIgnoreObstructions(entityMindPinataAnimalInst_s* mind, actor::actorMindGoal_WalkToDestinationIgnoreObstructions_s* goal) {
  avatar::avatarInst_s* actor = Actor(mind);
  entityBodyPinataInst_s* body = Body(actor);
  pad::padInfo_s* pad = Pad(actor);
  if (PinataFlag(body, kFlagBusy) != 0 || PinataFlag(body, kFlagMustTakeOff) != 0 || PinataFlag(body, pinataactor::kFlagAirborne) != 0) {
    return 5;
  }
  uint32_t done = 0;
  const actor::actorMindGoal_WalkTo_Common_s& walkTo = goal->extra._walkToDest.walkTo;
  const float sizeX = body->_turningCircle.currentRadius;
  const float sizeY = body->_turningCircle.smallestRadius;
  const float outer = sizeX * kRadiusScale + kMinRadius;
  const float scale = BodyAvatar(body)->scale.z;
  const float inner = sizeY * kRadiusScale + kMinRadius;
  const float fracTopSpeed = goal->runtime.walkTo.fracTopSpeed;
  const float distBeforeDecel = walkTo.distBeforeDecel;
  const float distThreshold = walkTo.distThreshold;
  const float outerScaled = outer * scale;
  const float innerScaled = inner * scale;
  const float outerRadius = std::max(kMinRadius, outerScaled);
  const float innerRadius = std::max(kMinRadius, innerScaled);
  // The original also passes four node query words the walk never reads (it uses the default query); b is 1.
  const uint32_t status = support::supportPinataActorMindInputGenerateWalkToPointXZ(&mind->mind, pad, Destination(mind), outerRadius, innerRadius, distThreshold, distBeforeDecel, fracTopSpeed, 0u, &done, 1u);
  // Frame rate fix: the original keeps 0.7 of the previous stick each frame, so above 30 fps the animal followed its
  // route's turns sooner. Kept per console frame over the frame's seconds instead.
  const float keep = frame_rate::KeepOver(kStickKeep, frame_rate::FrameSeconds());
  const float take = 1.0f - keep;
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
  return status;
}
DETIP_NATIVE(sub_82393B90, entityMindPinataAnimalAchieveGoal_WalkToDestIgnoreObstructions);

}  // namespace detip::native::entity
