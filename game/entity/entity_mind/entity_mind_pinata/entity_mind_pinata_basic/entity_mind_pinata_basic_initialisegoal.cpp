// entity_mind_pinata_basic_initialisegoal, native: the basic pinata mind's goal set up: after the actor mind's own, the
// goals that need it check the body can do them and fill in their start values.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_initialisegoal.h"

#include "core/native.h"
#include "game/actor/actor_body.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_achievegoal/entity_mind_pinata_basic_achievegoal_takeoff.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_support.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kMoveCanFly = 2;  // the juice's movement flags (its runtime's hasFlagsTo): the pinata can fly

// The pinata body flags the set up reads (their byte from the flags at +1040).
constexpr uint32_t kFlagFlying = 18;
constexpr uint32_t kFlagInAir = 22;
constexpr uint32_t kFlagClimbing = 52;
constexpr uint32_t kFlagNoWalking = 94;

constexpr float kDefaultTurnRate = 120.0f;  // 821613FC
constexpr float kUnsetTurnRate = -1.0f;     // 820F5ABC

// The body's deflect mode set to mode and its deflect priority worked out again from its size.
void SetDeflect(actor::actorBodyInst_s* body, uint32_t mode) {
  actor::actorBodyHitSetDeflectMode(body, mode);
  entityBodyPinataDeflectSetPriorityFromLogicalSize(EntityPinataBodyOf(body));
}

}  // namespace

// _entityMindPinataBasicInitialiseGoal(mind, goal): the actor mind's set up first (its status unless it is 1, ready),
// then by the goal's id: the climb around, to a random height between the goal's bounds from where the pinata is (when
// it can climb, body flag 52); the goals that end at once when a body flag says they are done or can't be done (get
// flying, get standing, get walking, land immediately); set hits enabled, turning the actor's hits on or off and its
// deflect mode with them; the take off; and the three waits, each given a rate of 120 by default. Returns 2 (ready), 5
// (failed) or 1 for a goal with no set up.
uint32_t _entityMindPinataBasicInitialiseGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  avatar::avatarInst_s* actor = mind->actor;
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
  const uint32_t status = actor::_actorMindInitialiseGoal(mind, goal);
  if (static_cast<int32_t>(status) != 1) {
    return status;
  }
  switch (goal->id) {
    case actor::actorMindGoalId_ClimbAround: {
      if (BodyFlag(body, kFlagClimbing) == 0) {
        return basic::kStatusFailed;
      }
      auto* climb = basic::GoalAs<actor::actorMindGoal_ClimbAround_s>(goal);
      const float random = actor::RandomUnit();
      const float low = climb->extra.stopMinTime;
      const float high = climb->extra.stopMaxTime;
      climb->runtime.stopTimer = low + (high - low) * random;
      ml::mlVec position;
      avatar::avatarPosGet(actor, &position);
      mind->destinationPositionStack[mind->destinationPositionIndex] = position;
      climb->runtime.escapeCollisionNode = -1;
      climb->runtime.collisionFree = 1;
      return basic::kStatusAchieved;
    }
    case actor::actorMindGoalId_GetFlying:
      if (BodyFlag(body, kFlagFlying) != 0) {
        return basic::kStatusFailed;
      }
      basic::GoalAs<actor::actorMindGoal_GetFlying_s>(goal)->runtime.addedTakeOffGoal = 0;
      return basic::kStatusAchieved;
    case actor::actorMindGoalId_GetStanding:
    case actor::actorMindGoalId_GetStandingQuick:
      if ((body->pinataBody.actorBody._flag.bitArray.base[6] & 0x04) != 0) {
        return basic::kStatusFailed;
      }
      basic::GoalAs<actor::actorMindGoal_GetStanding_s>(goal)->runtime._common.attempts = 0;
      return basic::kStatusAchieved;
    case actor::actorMindGoalId_GetWalking: {
      const uint8_t* flags = body->pinataBody.actorBody._flag.bitArray.base;
      if ((flags[6] & 0x04) != 0 || (flags[7] & 0x08) != 0) {
        return basic::kStatusFailed;
      }
      auto* getWalking = basic::GoalAs<actor::actorMindGoal_GetWalking_s>(goal);
      if (getWalking->extra.allowTiptoe != 0 && BodyFlag(body, kFlagNoWalking) != 0) {
        return basic::kStatusFailed;
      }
      getWalking->runtime._common.attempts = 0;
      return basic::kStatusAchieved;
    }
    case actor::actorMindGoalId_LandImmediately:
      return BodyFlag(body, kFlagInAir) != 0 ? basic::kStatusAchieved : basic::kStatusFailed;
    case actor::actorMindGoalId_SetHitsEnabled: {
      // The actor's hit mask is cleared. Hits on: the hits are built again and a deflect mode other than 1 becomes 1.
      // Off: the actor's deflect surfaces are cleared too and a deflect mode of 1 becomes 0. Either way the body's hit
      // sphere is marked not valid.
      const bool hitsOn = basic::GoalAs<actor::actorMindGoal_SetHitsEnabled_s>(goal)->extra.enableHits != 0;
      actor->_hit.hitMask = 0;
      if (hitsOn) {
        avatar::avatarHit_meInitialiseHits(actor);
        actor::actorBodyInst_s* current = actor::ActorOf(actor)->body;
        if (current->_hit.deflection.mode != 1) {
          SetDeflect(current, 1u);
        }
      } else {
        actor->_deflect.surfaceMask = 0;
        actor::actorBodyInst_s* current = actor::ActorOf(actor)->body;
        if (current->_hit.deflection.mode == 1) {
          SetDeflect(current, 0u);
        }
      }
      pinataactor::PinataBodyOf(actor::ActorOf(actor)->body.get())->hit.sphere.validWp = 0;
      return basic::kStatusAchieved;
    }
    case actor::actorMindGoalId_TakeOff: {
      const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
      if ((juice->runtime.hasFlagsTo & kMoveCanFly) == 0 || BodyFlag(body, kFlagFlying) != 0) {
        return basic::kStatusFailed;
      }
      return entityMindPinataBasicInitialiseGoal_TakeOff(mind, goal);
    }
    case actor::actorMindGoalId_WaitForFlag:
      basic::GoalAs<actor::actorMindGoal_WaitForFlag_s>(goal)->runtime.timeOut = kDefaultTurnRate;
      return basic::kStatusAchieved;
    case actor::actorMindGoalId_WaitForPath: {
      auto* wait = basic::GoalAs<actor::actorMindGoal_WaitForPath_s>(goal);
      const float rate = wait->extra.time;
      wait->runtime.timeOut = rate == kUnsetTurnRate ? kDefaultTurnRate : rate;
      return basic::kStatusAchieved;
    }
    case actor::actorMindGoalId_WaitForPinataBodyFlag:
      basic::GoalAs<actor::actorMindGoal_WaitForPinataBodyFlag_s>(goal)->runtime.timeOut = kDefaultTurnRate;
      return basic::kStatusAchieved;
    default:
      return basic::kStatusProcessing;
  }
}
DETIP_NATIVE(sub_8239BDB0, _entityMindPinataBasicInitialiseGoal);

}  // namespace detip::native::entity
