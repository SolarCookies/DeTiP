#pragma once

// entity strategy, native: the functions of the animal message, interrupt, interrupt method table, interest,
// investigate reaction, directed and smash files (one part of the module's declarations, gathered into
// entity_strategy.h when the module is done). Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/table/table_types.h"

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

struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::entity {

// An interrupt handler definition: the strategy an interrupt leads to and the handler method (the table module's
// interruptHandlerDefinition_s).
using interruptHandlerDefinition_s = table::interruptHandlerDefinition_s;

// A directed id's callbacks (the blocks of the directed commands' path callbacks; the static table of them at 82BF7C50
// is indexed by directed id), as entityStrategyPinataAnimalDirectedFunction_Serialise names them.
using entityStrategyPinataAnimalDirectedFunction_s = entityStrategyPinataAnimalDirectedPathCallback_s;

// What every directed id structure starts with (8 bytes), and the Null directed id's.
struct entityStrategyPinataAnimalDirectedId_Common_Structure_s {
  int32_t directedId;
  int32_t sizeOf;
};

struct entityStrategyPinataAnimalDirectedId_Null_Structure_s {
  entityStrategyPinataAnimalDirectedId_Common_Structure_s common;
};

// An avatar of interest and its class (8 bytes, the blocks of the interest info list).
struct entityStrategyPinataAnimalInterestInfo_s {
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t interest;
};

// What meIsCandidateOfInterest is given about the search (meFindClose's candidate data): the strategy, whether the
// avatar must be seen, and which tests are passed over (carried animals, scary ones, busy ones, avoided ones).
struct entityStrategyPinataAnimalInterestParams_s {
  entityStrategyPinataAnimalInst_s* strategy;  // +0x00
  uint32_t mustBeSeen;                         // +0x04
  uint32_t allowCarried;                       // +0x08
  uint32_t allowScary;                         // +0x0C
  uint32_t allowBusy;                          // +0x10
  uint32_t allowAvoided;                       // +0x14
};

// An avatar's three interest scores, each 0 to 1 (meEvaluateInterest).
struct entityStrategyPinataAnimalInterestScores_s {
  float rank;
  float time;
  float nearness;
};

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_interrupt.cpp
int32_t entityStrategyPinataAnimalInterruptIsActivelyHandledByStrategy(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, avatar::avatarInst_s* actor);
int32_t entityStrategyPinataAnimalInterruptHandleSingle(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask);
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);
void entityStrategyPinataAnimalInterruptClearAllHandledByStrategy(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId);
void entityStrategyPinataAnimalInterruptRunDefaultHandler(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalInterruptFire(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalInterrupt_meInitialisePriorityOrderTable();
int32_t entityStrategyPinataAnimalInterrupt_meHandleInterrupt(entityStrategyPinataAnimalInst_s* strategy, interruptMask_s* interrupt, const interruptHandlerDefinition_s* definition, uint32_t mask);
void entityStrategyPinataAnimalInterrupt_meCallExitInterrupted(entityStrategyPinataAnimalInst_s* strategy);
uint32_t entityStrategyPinataAnimalInterrupt_meGetInterruptIndex(uint32_t mask);
int32_t interruptMask_Serialise(serialise::serialiseStream_s* stream, interruptMask_s* mask);
int32_t entityStrategyPinataAnimalInterrupt_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInterrupt_s* interrupt);
int32_t interruptHandlerDefinition_Serialise(serialise::serialiseStream_s* stream, interruptHandlerDefinition_s* definition);
int32_t interruptHandlerTableRow_Serialise(serialise::serialiseStream_s* stream, table::interruptHandlerTableRow_s* row);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_interrupt/entity_strategy_pinata_animal_interrupt_methodtable.cpp
const table::interruptHandlerTableRow_s* entityStrategyPinataAnimalInterruptGetHandlerMethodTable(avatar::avatarInst_s* actor);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_message.cpp. The handled word is the third argument the
// original passes the current strategy's message slot: a slot that takes the message sets it to keep the default
// handler from seeing it. Native only.
uint32_t& entityStrategyPinataAnimalMessageHandled();
uint32_t entityStrategyPinataAnimalMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
uint32_t entityStrategyPinataAnimal_meDefaultHandler(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg);
void entityStrategyPinataAnimal_meAvatarRemoved(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_interest.cpp
uint32_t entityStrategyPinataAnimalInterestClassify(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target);
uint32_t entityStrategyPinataAnimalInterestSelectBestTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s** out, uint32_t mustBeSeen, uint32_t allowCarried, uint32_t allowScary, uint32_t allowBusy);
uint32_t meIsCandidateOfInterest(const entityStrategyPinataAnimalInterestParams_s* params, avatar::avatarInst_s* target);
avatar::avatarInst_s* meSelectInterest(entityStrategyPinataAnimalInst_s* strategy, ds::dsList2_s* infos, float range);
void meEvaluateInterest(entityStrategyPinataAnimalInterestScores_s* out, const ml::mlVec* pos, const entityStrategyPinataAnimalInterestInfo_s* info, const uint32_t* ranks, float rangeSquared);
void meBuildInterestInfoList(entityStrategyPinataAnimalInst_s* strategy, ds::dsList2_s* infos, const ds::dsList2_s* candidates);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_investigate/entity_strategy_pinata_animal_investigate_reaction.cpp
int32_t entityStrategyPinataAnimalInvestigateReactionBegin(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target, int32_t kind);
int32_t entityStrategyPinataAnimalInvestigate_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInvestigate_s* investigate);
int32_t entityStrategyPinataAnimalReactToNearbyInterest_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalReactToNearbyInterest_s* react);
int32_t entityStrategyPinataAnimalInvestigateReactionInst_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalInvestigateReactionInst_s* reaction);
uint32_t meSelectReactionFromAggression(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target);
int32_t meBeginReactionToFruitAndVeg(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind);
int32_t meTickReactionToFruitAndVeg(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy, actor::actorMindInst_s* mind);
int32_t meEatFood(entityStrategyPinataAnimalInvestigateReactionInst_s* reaction, entityStrategyPinataAnimalInst_s* strategy);
uint32_t meSelectWalkAwayDestination(ml::mlVec* out, avatar::avatarInst_s* actor, avatar::avatarInst_s* from);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_directed.cpp
void entityStrategyPinataAnimalDirectedTick(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalDirectedGive(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, const ml::mlVec* pos, int32_t command, uint8_t flag);
void entityStrategyPinataAnimalDirectedAccept(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalDirectedCompletedTryReissueAsPending(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalDirectedGetWp(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out);
int32_t meEndOfPathMateWithTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathEatTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathDrinkTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathHuntTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathRunAwayScared(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathStartFightWithRival(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* rival, int32_t strategyId);
int32_t meEndOfPathMeetTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathBeHuntedByTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathUseToyPod(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathGoInsideHouse(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathGoInsideProduceShed(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathGoInsideGym(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathGoClimbTree(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathGoInsideHouseBlock(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathGoInsideMine(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathEatTargetAtEndOfPath(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathPerchOnTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathDistractDastardos(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meEndOfPathSpecialAbilityOnTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathWeedTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meStartOfPathInteractWithHelper(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, int32_t strategyId);
int32_t meGoToPerch(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, int32_t strategyId);
void entityStrategyPinataAnimalDirected_meAddRuntimeCallbacks(entityStrategyPinataAnimalInst_s* strategy);
void entityStrategyPinataAnimalDirected_meGetTargetPos(ml::mlVec* out, avatar::avatarInst_s* target, const ml::mlVec* pos);
int32_t entityStrategyPinataAnimalDirectedFunction_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedFunction_s* function);
int32_t entityStrategyPinataAnimalDirectedId_Common_Structure_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedId_Common_Structure_s* common);
int32_t entityStrategyPinataAnimalDirectedId_Null_Structure_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedId_Null_Structure_s* directed);
int32_t entityStrategyPinataAnimalDirectedCommand_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalDirectedCommand_s* command);

// entity_strategy_pinata_animal/entity_strategy_pinata_animal_smash.cpp
int32_t entityStrategyPinataAnimalSmashBegin(entityStrategyPinataAnimalInst_s* strategy);
int32_t entityStrategyPinataAnimalSmashTick(entityStrategyPinataAnimalInst_s* strategy, uint32_t* outContinue);
void entityStrategyPinataAnimalSmashFindApproachPosition(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, avatar::avatarInst_s* target);
void entityStrategyPinataAnimalSmashAvatarRemoved(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);
int32_t entityStrategyPinataAnimalSmash_meSetMode(entityStrategyPinataAnimalInst_s* strategy, int32_t mode);
int32_t entityStrategyPinataAnimalSmash_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalSmash_s* smash);

}  // namespace detip::native::entity
