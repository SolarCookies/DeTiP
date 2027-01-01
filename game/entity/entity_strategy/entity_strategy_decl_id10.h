#pragma once

// entity strategy, native: the functions of a range of the strategy id files (entity_strategy_pinata_animal_id) (one part of the module's declarations, gathered into
// entity_strategy.h when the module is done). Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// The strategy files entity_strategy_pinata_animal_id_ruffianvandalise.cpp to _storkdeliveregg.cpp (the slots, and
// each strategy's own sub state or mode setter).

// _ruffianvandalise.cpp
float entityStrategyPinataAnimalIdRuffianVandaliseCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdRuffianVandaliseIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdRuffianVandaliseInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdRuffianVandaliseTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdRuffianVandaliseMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdRuffianVandaliseRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdRuffianVandalise_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
uint32_t entityStrategyPinataAnimalIdRuffianVandalise_meAimForTarget(entityStrategyPinataAnimalInst_s* strategy);

// _scared.cpp
float entityStrategyPinataAnimalIdScaredCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdScaredInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdScaredTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdScaredRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdScared_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
uint32_t entityStrategyPinataAnimalIdScared_meSelectAndGoToDestination(entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind, avatar::avatarInst_s* actor);

// _seedosaftertalk.cpp
void entityStrategyPinataAnimalIdSeedosAfterTalkInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosAfterTalkTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosAfterTalkMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdSeedosAfterTalkRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosAfterTalk_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
uint32_t entityStrategyPinataAnimalIdSeedosAfterTalk_meShouldGiveSeed(entityStrategyPinataAnimalInst_s* strategy);

// _seedosathome.cpp
float entityStrategyPinataAnimalIdSeedosAtHomeCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosAtHomeInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosAtHomeTick(entityStrategyPinataAnimalInst_s* strategy);

// _seedoshit.cpp
void entityStrategyPinataAnimalIdSeedosHitInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosHitTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosHitRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosHit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _seedosinspectplants.cpp
void entityStrategyPinataAnimalIdSeedosInspectPlantsInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosInspectPlantsTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosInspectPlantsMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdSeedosInspectPlantsRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _seedoslookforseeds.cpp
void entityStrategyPinataAnimalIdSeedosLookForSeedsInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosLookForSeedsTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosLookForSeedsRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosLookForSeeds_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _seedosthrowintogarden.cpp
void entityStrategyPinataAnimalIdSeedosThrowIntoGardenInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosThrowIntoGardenTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosThrowIntoGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _seedosthrowweeds.cpp
void entityStrategyPinataAnimalIdSeedosThrowWeedsInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosThrowWeedsTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosThrowWeeds_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _seedoswaitforplayertalk.cpp
void entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosWaitForPlayerTalkTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosWaitForPlayerTalk_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _seedoswarptoperimeter.cpp
float entityStrategyPinataAnimalIdSeedosWarpToPerimeterCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdSeedosWarpToPerimeterRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSeedosWarpToPerimeter_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _sellsomething.cpp
void entityStrategyPinataAnimalIdSellSomethingInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSellSomethingTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSellSomething_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t state);

// _sick.cpp
void entityStrategyPinataAnimalIdSickInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSickTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSickMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdSickRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSick_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
void entityStrategyPinataAnimalIdSick_meStopBeingSick(avatar::avatarInst_s* actor);

// _sleep.cpp
float entityStrategyPinataAnimalIdSleepCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSleepInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSleepTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSleepRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSleepExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSleep_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
int32_t meIsOnWater(avatar::avatarInst_s* actor, garden::gardenMain_s* garden);

// _specialability.cpp
float entityStrategyPinataAnimalIdSpecialAbilityCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdSpecialAbilityIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdSpecialAbilityRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbility_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);

// _specialabilityauto.cpp
float entityStrategyPinataAnimalIdSpecialAbilityAutoCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdSpecialAbilityAutoIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityAutoInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityAutoTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSpecialAbilityAutoMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdSpecialAbilityAuto_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);

// _stand.cpp
void entityStrategyPinataAnimalIdStandInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdStandTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdStand_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// _storkathome.cpp
void entityStrategyPinataAnimalIdStorkAtHomeInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdStorkAtHomeTick(entityStrategyPinataAnimalInst_s* strategy);

// _storkdeliveregg.cpp
float entityStrategyPinataAnimalIdStorkDeliverEggIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdStorkDeliverEggInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdStorkDeliverEggTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdStorkDeliverEggMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdStorkDeliverEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
int32_t meCheckHouseNotBusy(void* search, avatar::avatarInst_s* house);
int32_t meFindAlternativeDeliveryHouse(entityStrategyPinataAnimalInst_s* strategy);

}  // namespace detip::native::entity
