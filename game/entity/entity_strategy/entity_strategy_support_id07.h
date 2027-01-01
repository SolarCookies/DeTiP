#pragma once

// entity strategy, native: what the id07 part's strategy files share (stage 1 entity_strategy_support2.h, the pest
// parts; gathered into the support header when the module is done): the actor's juice and stats, the pinata body's
// flag bytes, the smash and item list clean up every pest's Release does, the cheer and disappointment goals, and the
// harm counters a pest keeps against its stats' limits.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id07.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "lib/crt/crt.h"

namespace detip::native::entity::strategy::id07 {

using pinatajuice::JuiceOf;

// An avatar's stats (the juice's stats unit, its data), or null when it has none.
inline stats::statsCommon_s* AvatarStats(const avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

// An animal's stats (stage 1 ActorParams: the actor's +0xAD0, its +0), or null.
inline stats::statsActorAnimal_s* AnimalStats(const avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  return juice->statsUnit != nullptr ? stats::StatsAs<stats::statsActorAnimal_s>(static_cast<stats::statsCommon_s*>(juice->statsUnit->common)) : nullptr;
}

// A pinata body's flag byte, by its guest offset in the body (the flag bytes start at +1040).
inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - 1040];
}

// The pest's harm strategies stay blocked for the stats' delay once one ran (1168 is the id they block).
inline constexpr int32_t kStrategyPestHarm = 1168;

// Leaving a smash: the opponent asked for (the answer is dropped), the smash marked released and its assets freed.
inline void ReleaseSmash(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  support::supportPinataMsg_Send_GetOpponent(actor);
  strategy->_smash.mode = 4;
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->_smash.loadUnit.unit);
}

// The item list dropped (its owner reset first).
inline void DropItemList(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_pestTargetItem.owningStrategy = kStrategyIdNone;
  ds::dsList2Destruct(&strategy->_pestTargetItem.itemList);
}

// The item list dropped when the running strategy built it, as the pests' Release slots do.
inline void DropOwnItemList(entityStrategyPinataAnimalInst_s* strategy) {
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == strategy->_pestTargetItem.owningStrategy) {
    DropItemList(strategy);
  }
}

// The goals of a pest that did its harm: stand, wait 0.75 to 1.5 seconds, cheer.
inline void AddCheerGoals(actor::actorMindInst_s* mind) {
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddWaitGoal(mind, 0.75f, 1.5f);  // 8212BF74, 820F5AA8
  AddTransitionThenStand(mind, kTransitionCheer);
}

// The goals of a pest that failed: stand, look disappointed.
inline void AddDisappointGoals(actor::actorMindInst_s* mind) {
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionDisappoint);
}

// The harm strategies blocked for the stats' harm delay.
inline void BlockHarmStrategies(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyPestHarm, statsActorAnimalGetPestHarmDelay(AnimalStats(Actor(strategy))));
}

// A pest harm done: the harm strategies blocked, the harm's counter (one of the pest's three) counted, and unless the
// pest now leaves the garden it picks something else to do.
inline void PestHarmDone(entityStrategyPinataAnimalInst_s* strategy, int32_t* counter) {
  BlockHarmStrategies(strategy);
  *counter += 1;
  if (entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 1) == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}

}  // namespace detip::native::entity::strategy::id07
