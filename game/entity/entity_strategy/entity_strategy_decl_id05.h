#pragma once

// entity strategy, native: the functions of the id05 part's strategy files (entity_strategy_pinata_animal_id,
// goproducing to helperentergarden: GoProducing, GoSwimming, Groom, GrowUp, Guard, GuardEgg, Harvest, HatchedCheer and
// HelperEnterGarden), one part of the module's declarations, gathered into entity_strategy.h when the module is done.
// Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::entity {

// entity_strategy_pinata_animal_id_goproducing.cpp
float entityStrategyPinataAnimalIdGoProducingCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdGoProducingIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoProducingInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoProducingTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoProducingRelease(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalIdGoProducing_meHandleInterrupts(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoProducing_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id_goswimming.cpp
float entityStrategyPinataAnimalIdGoSwimmingCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdGoSwimmingIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoSwimmingInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoSwimmingTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoSwimmingRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGoSwimming_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id_groom.cpp
float entityStrategyPinataAnimalIdGroomCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGroomInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGroomTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGroomRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGroom_meFinish(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGroom_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id_growup.cpp
float entityStrategyPinataAnimalIdGrowUpCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGrowUpInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGrowUpTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGrowUpMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdGrowUpRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGrowUp_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode);
void entityStrategyPinataAnimalIdGrowUp_meRecordFirstHatch(int32_t tag);
void entityStrategyPinataAnimalIdGrowUp_meSendHatchedAlert(avatar::avatarInst_s* actor);

// entity_strategy_pinata_animal_id_guard.cpp
float entityStrategyPinataAnimalIdGuardCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdGuardIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuardInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuardTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuardMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdGuardRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuard_meSearchIfNeeded(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuard_meDoSearch(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuard_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// The scare search's filter (sub_82468168): whether other, found around the guard avatar, should be scared. The scene
// module's sceneSearchFindClosestScaryAvatar calls it.
int32_t meCustomSearchShouldBeScared(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);

// entity_strategy_pinata_animal_id_guardegg.cpp
float entityStrategyPinataAnimalIdGuardEggCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuardEggInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuardEggTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdGuardEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
int32_t entityStrategyPinataAnimalIdGuardEgg_meDefendTick(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_harvest.cpp
float entityStrategyPinataAnimalIdHarvestCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdHarvestIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHarvestInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHarvestTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHarvestMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdHarvestRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHarvest_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
void entityStrategyPinataAnimalIdHarvest_meSearchIfNeeded(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos);

// entity_strategy_pinata_animal_id_hatchedcheer.cpp
void entityStrategyPinataAnimalIdHatchedCheerInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHatchedCheerTick(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_helperentergarden.cpp
void entityStrategyPinataAnimalIdHelperEnterGardenInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHelperEnterGardenTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHelperEnterGardenMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdHelperEnterGardenRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdHelperEnterGarden_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

}  // namespace detip::native::entity
