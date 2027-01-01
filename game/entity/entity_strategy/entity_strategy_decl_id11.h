#pragma once

// entity strategy, native: the functions of a range of the strategy id files (entity_strategy_pinata_animal_id) (one part of the module's declarations, gathered into
// entity_strategy.h when the module is done). Each is marked with its guest symbol where it is defined.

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

namespace detip::native::actor {

struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::entity {

// entity_strategy_pinata_animal_id_subgardenselectbehaviour.cpp
float entityStrategyPinataAnimalIdSubGardenSelectBehaviourCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSubGardenSelectBehaviourInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSubGardenSelectBehaviourRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdSubGardenSelectBehaviourTick(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalSubGardenSelectBehaviour_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSubSelector_s<2>* behaviour);

// entity_strategy_pinata_animal_id_talktoplayer.cpp
float entityStrategyPinataAnimalIdTalkToPlayerCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTalkToPlayerInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTalkToPlayerRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTalkToPlayerTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTalkToPlayerMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdTalkToPlayerExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_tinker.cpp
float entityStrategyPinataAnimalIdTinkerCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdTinkerIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTinkerInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTinkerRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTinkerTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTinkerMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdTinker_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState);
void entityStrategyPinataAnimalIdTinker_meReleaseHeldObject(entityStrategyPinataAnimalInst_s* strategy);
void meDoTinkering(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body);
void meForgetTinkerListAndGoHome(entityStrategyPinataAnimalInst_s* strategy);
int32_t meTinkerNextMarkedAvatar(entityStrategyPinataAnimalInst_s* strategy);
void meCreateParticles(entityStrategyPinataAnimalInst_s* strategy, const char* aid);

// entity_strategy_pinata_animal_id_trampled.cpp
void entityStrategyPinataAnimalIdTrampledInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrampledTick(entityStrategyPinataAnimalInst_s* strategy);

// entity_strategy_pinata_animal_id_trampleruffian.cpp
float entityStrategyPinataAnimalIdTrampleRuffianIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrampleRuffianInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrampleRuffianRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrampleRuffianTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrampleRuffianMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdTrampleRuffian_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// entity_strategy_pinata_animal_id_trappedattract.cpp
float entityStrategyPinataAnimalIdTrappedAttractCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdTrappedAttractIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedAttractInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedAttractRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedAttractTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedAttractMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void meMakeGardenHelperEscape(avatar::avatarInst_s* actor);
void entityStrategyPinataAnimalIdTrappedAttract_meOnMaxWarningsExceeded(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalIdTrappedAttract_meDetectAlreadyFreed(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedAttract_meSelectActorSpecificIdleAnimation(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor);
void meOnWalkingOutInit(entityStrategyPinataAnimalInst_s* strategy);
void meSetSubStateX(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState, const char* file, uint32_t line);

// entity_strategy_pinata_animal_id_trappedbreakout.cpp
float entityStrategyPinataAnimalIdTrappedBreakoutCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedBreakoutInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedBreakoutTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedBreakoutMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimalIdTrappedBreakout_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);

// entity_strategy_pinata_animal_id_trappedbygate.cpp (with the shared empty slot and the coin turning slots)
float entityStrategyPinataAnimalIdTrappedByGateCanDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedByGateInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedByGateTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTrappedByGate_meSelectActorSpecificIdleAnimation(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
void entityStrategyPinataAnimalIdTrappedByGate_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState);
void emptyFunction();
float entityStrategyPinataAnimalIdTurnAnimalIntoCoinsIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTurnAnimalIntoCoinsInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTurnAnimalIntoCoinsTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTurnAnimalIntoCoinsMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);

// entity_strategy_pinata_animal_id_unpack.cpp (with the coin turning and toy pod slots)
void entityStrategyPinataAnimalIdUnpackInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdUnpackTick(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdTurnSelfIntoCoinsCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdTurnSelfIntoCoinsIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTurnSelfIntoCoinsInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdTurnAnimalIntoCoins_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t state);
float entityStrategyPinataAnimalIdUseToyPodCanDo(entityStrategyPinataAnimalInst_s* strategy);
float entityStrategyPinataAnimalIdUseToyPodIntendToDo(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdUseToyPodInit(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdUseToyPodTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdUseToyPodRelease(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalIdUseToyPodExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);

}  // namespace detip::native::entity
