#pragma once

// entity strategy, native: the functions of the id12 part's strategy files (entity_strategy_pinata_animal_id, visit to
// wretched) (one part of the module's declarations, gathered into entity_strategy.h when the module is done). Each is
// marked with its guest symbol where it is defined. The helpers each file keeps to itself are not declared here.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity {

// entity_strategy_pinata_animal_id_visit.cpp (with the toy pod use the linker placed there)
float entityStrategyPinataAnimalIdVisitCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdVisitIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdVisitInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdVisitTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdVisitRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdVisit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
void entityStrategyPinataAnimalIdUseToyPodMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
uint32_t entityStrategyPinataAnimalIdUseToyPodGetUsePosition(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, ml::mlVec* out);
void entityStrategyPinataAnimalIdUseToyPod_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
void entityStrategyPinataAnimalIdUseToyPodCheckPod(entityStrategyPinataAnimalInst_s* strategy);
int32_t meIsFreeToyPod(void* search, avatar::avatarInst_s* pod);  // the toy pod search's filter (a scenePinataSearchExtraFunc)

// entity_strategy_pinata_animal_id_visitinvestigate.cpp
float entityStrategyPinataAnimalIdVisitInvestigateCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdVisitInvestigateIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdVisitInvestigateInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdVisitInvestigateTick(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_waitforinterrupt.cpp
float entityStrategyPinataAnimalIdWaitForInterruptCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWaitForInterruptInit(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_walkfromegg.cpp
void entityStrategyPinataAnimalIdWalkFromEggInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWalkFromEggTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWalkFromEggRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWalkFromEggExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWalkFromEgg_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id_walkthrough.cpp (with the peek strategy's Release)
void entityStrategyPinataAnimalIdWalkthroughStart(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWalkthroughTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdPeekRelease(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_wander.cpp
float entityStrategyPinataAnimalIdWanderCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdWanderIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWanderInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWanderTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWanderRelease(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_water.cpp
float entityStrategyPinataAnimalIdWaterCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdWaterIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWaterInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWaterTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWaterMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdWaterRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWater_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
int32_t entityStrategyPinataAnimalIdWaterPlantRef_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalIdWaterPlantRef_s* ref);

// entity_strategy_pinata_animal_id_weed.cpp
float entityStrategyPinataAnimalIdWeedCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdWeedIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWeedInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWeedTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWeedMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdWeedRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWeed_meDoSearch(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* pos);

// entity_strategy_pinata_animal_id_wretched.cpp
void entityStrategyPinataAnimalIdWretchedInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWretchedTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWretchedRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdWretched_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

}  // namespace detip::native::entity
