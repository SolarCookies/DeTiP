// entity_strategy_pinata_animal_id_distractdastardos, native: the DistractDastardos strategy: an animal goes up to
// Dastardos and keeps him busy.

#include <cstring>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr float kArriveDistanceSquared = 0.00390625f;  // 0x82161444
constexpr uint32_t kSubStateApproach = 3;
constexpr uint32_t kSubStateDistract = 4;
constexpr uint32_t kSubStateDone = 40;
constexpr uint32_t kSubStateSpecial = 43;
constexpr uint32_t kSubStateInterrupted = 48;
constexpr int32_t kStrategyIdSpecialAbility = 1213;
constexpr uint32_t kMsgAvatarGone = 160;

// objMsg_e 160: an avatar goes away.
struct entityMsgAvatarGone_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// meMoveTick(strategy): once the move is over the strategy ends (43), or is disappointed (40) when it failed.
void meMoveTick(entityStrategyPinataAnimalInst_s* strategy) {
  uint32_t reached = 0;
  if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
    return;
  }
  entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(strategy, reached != 0 ? kSubStateSpecial : kSubStateDone);
}
DETIP_NATIVE(sub_8244E218, meMoveTick);

}  // namespace

// entityStrategyPinataAnimalIdDistractDastardosIntendToDo(strategy): 1 when the strategy was offered Dastardos (kept),
// else 0; the offer is used up.
float entityStrategyPinataAnimalIdDistractDastardosIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (target == nullptr) {
    return 0.0f;
  }
  strategy->_specialAbility.target = target;
  return 1.0f;
}
DETIP_NATIVE(sub_8244DE20, entityStrategyPinataAnimalIdDistractDastardosIntendToDo);

// entityStrategyPinataAnimalIdDistractDastardosInit(strategy): the strategy starts in sub state 3.
void entityStrategyPinataAnimalIdDistractDastardosInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(strategy, kSubStateApproach);
}
DETIP_NATIVE(sub_8244DE50, entityStrategyPinataAnimalIdDistractDastardosInit);

// entityStrategyPinataAnimalIdDistractDastardosMessage(strategy, msg): Dastardos going away (160) ends it (43).
void entityStrategyPinataAnimalIdDistractDastardosMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  if (msg->id != kMsgAvatarGone || reinterpret_cast<entityMsgAvatarGone_s*>(msg)->avatar != strategy->_specialAbility.target) {
    return;
  }
  strategy->_specialAbility.target = nullptr;
  entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(strategy, kSubStateSpecial);
}
DETIP_NATIVE(sub_8244DF08, entityStrategyPinataAnimalIdDistractDastardosMessage);

// entityStrategyPinataAnimalIdDistractDastardosExitInterrupted(strategy) (DragonLeaveGarden's too): the mind's surface
// costs set back (reluctant ones avoided again for a rested animal); the strategy ends (sub state 48).
void entityStrategyPinataAnimalIdDistractDastardosExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  AdjustSurfaceCosts(ActorMind(Actor(strategy)), 0);
  strategy->subState = static_cast<int32_t>(kSubStateInterrupted);
}
DETIP_NATIVE(sub_8244DF38, entityStrategyPinataAnimalIdDistractDastardosExitInterrupted);

// entityStrategyPinataAnimalIdDistractDastardosTick(strategy): while heading for Dastardos (sub state 3) the animal
// starts distracting him (4) once it is within 1/16 of him; the move ticks in both.
void entityStrategyPinataAnimalIdDistractDastardosTick(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t subState = strategy->subState;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (subState == static_cast<int32_t>(kSubStateApproach)) {
    ml::mlVec own;
    ml::mlVec target;
    avatar::avatarPosGet(actor, &own);
    avatar::avatarPosGet(strategy->_specialAbility.target, &target);
    const float distance = DistanceSq(own, target);
    if (distance < kArriveDistanceSquared) {
      entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(strategy, kSubStateDistract);
    }
  } else if (subState != static_cast<int32_t>(kSubStateDistract)) {
    return;
  }
  meMoveTick(strategy);
}
DETIP_NATIVE(sub_8244DE58, entityStrategyPinataAnimalIdDistractDastardosTick);

// entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(strategy, subState): the approach walks or flies (move
// mask 3) to Dastardos; the distraction interrupts him for the time its stats' asset gives; the special state tries
// the animal's special ability on him (else it is done); done picks something else.
void entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kSubStateApproach: {
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.moveMask = 3;
      entityStrategyPinataAnimalMoveToActorX(&move, strategy->_specialAbility.target);
      return;
    }
    case kSubStateDistract: {
      avatar::avatarInst_s* actor = Actor(strategy);
      // Retail quirk: without a stats unit the original reads the aid at guest address 1464.
      const stats::statsManagerUnit_s* unit = PinataActorPart(actor)->juice.statsUnit;
      uint8_t aid[8] = {};
      if (unit != nullptr) {
        std::memcpy(aid, stats::statsCommonGetDistractionAid(unit->common), sizeof(aid));
      }
      // The distraction asset the stats name (the distract Dastardos ability, its record
      // support::supportPinataSpecialAbilityParams_s): its strength is how long Dastardos is kept off.
      const auto* data = static_cast<const support::supportPinataSpecialAbilityParams_s*>(asset::assetManOpen_821D1CD0(aid));
      const float seconds = data->strength;
      asset::assetManCloseUnitX(asset::meFindUnitByData(data));
      support::supportPinataMsg_Send_ActorInteruptDastardos(actor, seconds);
      return;
    }
    case kSubStateDone:
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return;
    case kSubStateSpecial: {
      strategy->_selectorTryToDoTargets.avatar = strategy->_specialAbility.target;
      const int32_t started = entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdSpecialAbility, &strategy->_selector);
      strategy->_selectorTryToDoTargets.avatar = nullptr;
      if (started == 0) {
        strategy->_specialAbility.target = nullptr;
        entityStrategyPinataAnimalIdDistractDastardos_meSetSubState(strategy, kSubStateDone);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244DFB8, entityStrategyPinataAnimalIdDistractDastardos_meSetSubState);

}  // namespace detip::native::entity
