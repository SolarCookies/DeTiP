#pragma once

// entity strategy, native: the functions of the Enter (with EmergencyLanding), Escape, Evolve, ExcludedSurfacePanic,
// Exercise and Exit strategy files (one part of the module's declarations, gathered into
// entity_strategy.h when the module is done). Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::actor {

struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_enter.cpp (with the retail only EmergencyLanding)
void entityStrategyPinataAnimalIdEmergencyLandingInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEmergencyLandingTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEmergencyLanding_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
void entityStrategyPinataAnimalIdEnter_meDoSomething(entityStrategyPinataAnimalInst_s* strategy, actor::actorBodyInst_s* body);
void entityStrategyPinataAnimalIdEnterInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEnterRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEnterTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEnter_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_escape.cpp
float entityStrategyPinataAnimalIdEscapeCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdEscapeIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEscapeInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEscapeRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEscape_meFail(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEscapeTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEscape_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_evolve.cpp
void entityStrategyPinataAnimalIdEvolve_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
float entityStrategyPinataAnimalIdEvolveCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEvolveInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEvolveRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdEvolveMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdEvolveTick(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_excludedsurfacepanic.cpp
void entityStrategyPinataAnimalIdExcludedSurfacePanicInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExcludedSurfacePanicRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExcludedSurfacePanicTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_exercise.cpp
void entityStrategyPinataAnimalIdExerciseRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExerciseMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
float entityStrategyPinataAnimalIdExerciseCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdExerciseIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExerciseInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExerciseTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExercise_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);

// entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_exit.cpp
float entityStrategyPinataAnimalIdExitCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdExitIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExitInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExitRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExitTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdExit_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
void entityStrategyPinataAnimalIdExit_meWanderOrDoSomething(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalIdExit_meCanBeDistracted(entityStrategyPinataAnimalInst_s* strategy);

}  // namespace detip::native::entity
