#pragma once

// entity strategy, native: what the native strategy files share (stage 1 entity_strategy_support.h and
// entity_strategy_support2.h): the actor a strategy drives and its mind, body and strategy as the entity objects they
// are, the goals the strategies add to the mind (with the names of the state transitions and body flags they play or
// wait on), and the move context most strategies start from.
//
// The strategies steer the animal through its actor's mind: they clear its goal list and add goals to it
// (actorMindGoalAdd), often filling a goal's own data right away, such as the name of the state transition it plays.

#include <cstdint>
#include <cstring>

#include "game/actor/actor.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_strategy/entity_strategy.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"

namespace detip::native::entity::strategy {

// The actor a strategy drives, and its parts. The actor's mind, body and strategy are the entity objects of a pinata
// animal (entityMindPinataAnimalInst_s, entityBodyPinataAnimalInst_s, entityStrategyPinataAnimalInst_s).
inline avatar::avatarInst_s* Actor(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_strategy.actor;
}

inline actor::actorMindInst_s* ActorMind(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->mind;
}

inline actor::actorBodyInst_s* ActorBody(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->body;
}

inline entityMindPinataAnimalInst_s* AnimalMind(avatar::avatarInst_s* actor) {
  return reinterpret_cast<entityMindPinataAnimalInst_s*>(ActorMind(actor));
}

inline entityBodyPinataAnimalInst_s* AnimalBody(avatar::avatarInst_s* actor) {
  return reinterpret_cast<entityBodyPinataAnimalInst_s*>(ActorBody(actor));
}

inline entityStrategyPinataAnimalInst_s* ActorStrategy(avatar::avatarInst_s* actor) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(static_cast<actor::actorStrategyInst_s*>(actor::ActorOf(actor)->strategy));
}

inline actor::actorMindInst_s* Mind(const entityStrategyPinataAnimalInst_s* strategy) {
  return ActorMind(Actor(strategy));
}

inline actor::actorBodyInst_s* Body(const entityStrategyPinataAnimalInst_s* strategy) {
  return ActorBody(Actor(strategy));
}

inline entityMindPinataAnimalInst_s* AnimalMind(const entityStrategyPinataAnimalInst_s* strategy) {
  return AnimalMind(Actor(strategy));
}

inline entityBodyPinataAnimalInst_s* AnimalBody(const entityStrategyPinataAnimalInst_s* strategy) {
  return AnimalBody(Actor(strategy));
}

// A word a support message carries, passed where its definition types it as a pointer (support_pinata_msg.h): the flag
// supportPinataMsg_Send_PlayerFocused carries at +4 (every stage 1 caller passes 0 or 1). Only until support gives that
// parameter its real type (a ui caller passes it as a pointer too).
template <typename T>
inline T* MsgWordAsPointer(uintptr_t word) {
  return reinterpret_cast<T*>(word);
}

// The mind reached the long way, actor to body and the body's actor back to its mind, as many strategies inline it.
inline actor::actorMindInst_s* MindThroughBody(avatar::avatarInst_s* actor) {
  return ActorMind(ActorBody(actor)->actor);
}

// The mind's goal list is empty.
inline bool GoalListEmpty(const actor::actorMindInst_s* mind) {
  return static_cast<ds::dsLinkedListNode_s*>(mind->_goal.sentinel.nextPtr) == nullptr;
}

// strncpy_s(dst, size, src, size - 1) as the goals' names are copied: at most size - 1 characters, then the terminator.
inline void CopyName(char* dst, uint32_t size, const char* src) {
  const size_t length = strnlen(src, size - 1);
  std::memcpy(dst, src, length);
  dst[length] = '\0';
}

// The goal data of a goal type, after the goal itself.
template <typename Goal>
Goal* GoalAs(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// The state transitions a strategy asks for (supportPinataActorStateTransition_e names, 0x820D6048 on, 128 bytes
// apart), played by a GoToStateUsingButtons goal.
inline constexpr const char* kTransitionNone = "supportPinataActorStateTransition_None";
inline constexpr const char* kTransitionBendDown = "supportPinataActorStateTransition_BendDown";
inline constexpr const char* kTransitionCall = "supportPinataActorStateTransition_Call";
inline constexpr const char* kTransitionCheer = "supportPinataActorStateTransition_Cheer";
inline constexpr const char* kTransitionClap = "supportPinataActorStateTransition_Clap";
inline constexpr const char* kTransitionClawDoor = "supportPinataActorStateTransition_ClawDoor";
inline constexpr const char* kTransitionClickFingers = "supportPinataActorStateTransition_ClickFingers";
inline constexpr const char* kTransitionCocoon = "supportPinataActorStateTransition_Cocoon";
inline constexpr const char* kTransitionCollectSweets = "supportPinataActorStateTransition_CollectSweets";
inline constexpr const char* kTransitionConcentrate = "supportPinataActorStateTransition_Concentrate";
inline constexpr const char* kTransitionCoughUp = "supportPinataActorStateTransition_CoughUp";
inline constexpr const char* kTransitionCoughUpSoil = "supportPinataActorStateTransition_CoughUpSoil";
inline constexpr const char* kTransitionCry = "supportPinataActorStateTransition_Cry";
inline constexpr const char* kTransitionDance = "supportPinataActorStateTransition_Dance";
inline constexpr const char* kTransitionDig = "supportPinataActorStateTransition_Dig";
inline constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";
inline constexpr const char* kTransitionDizzied = "supportPinataActorStateTransition_Dizzied";
inline constexpr const char* kTransitionDrink = "supportPinataActorStateTransition_Drink";
inline constexpr const char* kTransitionDryUpTarget = "supportPinataActorStateTransition_DryUpTarget";
inline constexpr const char* kTransitionEat = "supportPinataActorStateTransition_Eat";
inline constexpr const char* kTransitionFidget = "supportPinataActorStateTransition_Fidget";
inline constexpr const char* kTransitionFight = "supportPinataActorStateTransition_Fight";
inline constexpr const char* kTransitionFlirt = "supportPinataActorStateTransition_Flirt";
inline constexpr const char* kTransitionGiveDrugs = "supportPinataActorStateTransition_GiveDrugs";
inline constexpr const char* kTransitionGiveProp = "supportPinataActorStateTransition_GiveProp";
inline constexpr const char* kTransitionGroom = "supportPinataActorStateTransition_Groom";
inline constexpr const char* kTransitionHarvest = "supportPinataActorStateTransition_Harvest";
inline constexpr const char* kTransitionHarvestMiss = "supportPinataActorStateTransition_HarvestMiss";
inline constexpr const char* kTransitionHiding = "supportPinataActorStateTransition_Hiding";
inline constexpr const char* kTransitionHidingOutOf = "supportPinataActorStateTransition_HidingOutOf";
inline constexpr const char* kTransitionHit = "supportPinataActorStateTransition_Hit";
inline constexpr const char* kTransitionHidden = "supportPinataActorStateTransition_Hidden";
inline constexpr const char* kTransitionHowl = "supportPinataActorStateTransition_Howl";
inline constexpr const char* kTransitionHumanRocket = "supportPinataActorStateTransition_HumanRocket";
inline constexpr const char* kTransitionInvestigate = "supportPinataActorStateTransition_Investigate";
inline constexpr const char* kTransitionKillAnimal = "supportPinataActorStateTransition_KillAnimal";
inline constexpr const char* kTransitionKnockAndHide = "supportPinataActorStateTransition_KnockAndHide";
inline constexpr const char* kTransitionLaugh = "supportPinataActorStateTransition_Laugh";
inline constexpr const char* kTransitionListen = "supportPinataActorStateTransition_Listen";
inline constexpr const char* kTransitionMakeCoins = "supportPinataActorStateTransition_MakeCoins";
inline constexpr const char* kTransitionOpenGate = "supportPinataActorStateTransition_OpenGate";
inline constexpr const char* kTransitionParalysed = "supportPinataActorStateTransition_Paralysed";
inline constexpr const char* kTransitionPath = "supportPinataActorStateTransition_Path";
inline constexpr const char* kTransitionPathQuick = "supportPinataActorStateTransition_PathQuick";
inline constexpr const char* kTransitionPatrol = "supportPinataActorStateTransition_Patrol";
inline constexpr const char* kTransitionPerchQuick = "supportPinataActorStateTransition_PerchQuick";
inline constexpr const char* kTransitionPerformTrick = "supportPinataActorStateTransition_PerformTrick";
inline constexpr const char* kTransitionPickUp = "supportPinataActorStateTransition_PickUp";
inline constexpr const char* kTransitionPickUpNothing = "supportPinataActorStateTransition_PickUpNothing";
inline constexpr const char* kTransitionPoint = "supportPinataActorStateTransition_Point";
inline constexpr const char* kTransitionPointAndLaugh = "supportPinataActorStateTransition_PointAndLaugh";
inline constexpr const char* kTransitionPointToAlert = "supportPinataActorStateTransition_PointToAlert";
inline constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";
inline constexpr const char* kTransitionPretendAttack = "supportPinataActorStateTransition_PretendAttack";
inline constexpr const char* kTransitionPretendDie = "supportPinataActorStateTransition_PretendDie";
inline constexpr const char* kTransitionProduceReady = "supportPinataActorStateTransition_ProduceReady";
inline constexpr const char* kTransitionRemoveSurface = "supportPinataActorStateTransition_RemoveSurface";
inline constexpr const char* kTransitionRest = "supportPinataActorStateTransition_Rest";
inline constexpr const char* kTransitionRoar = "supportPinataActorStateTransition_Roar";
inline constexpr const char* kTransitionRotTarget = "supportPinataActorStateTransition_RotTarget";
inline constexpr const char* kTransitionScare = "supportPinataActorStateTransition_Scare";
inline constexpr const char* kTransitionScared = "supportPinataActorStateTransition_Scared";
inline constexpr const char* kTransitionShakeFist = "supportPinataActorStateTransition_ShakeFist";
inline constexpr const char* kTransitionShakeHead = "supportPinataActorStateTransition_ShakeHead";
inline constexpr const char* kTransitionShrug = "supportPinataActorStateTransition_Shrug";
inline constexpr const char* kTransitionSick = "supportPinataActorStateTransition_Sick";
inline constexpr const char* kTransitionSideStepLeft = "supportPinataActorStateTransition_SideStepLeft";
inline constexpr const char* kTransitionSideStepRight = "supportPinataActorStateTransition_SideStepRight";
inline constexpr const char* kTransitionSleep = "supportPinataActorStateTransition_Sleep";
inline constexpr const char* kTransitionSneakToTarget = "supportPinataActorStateTransition_SneakToTarget";
inline constexpr const char* kTransitionSpecialOnTarget = "supportPinataActorStateTransition_SpecialOnTarget";
inline constexpr const char* kTransitionStamp = "supportPinataActorStateTransition_Stamp";
inline constexpr const char* kTransitionStand = "supportPinataActorStateTransition_Stand";
inline constexpr const char* kTransitionStandQuick = "supportPinataActorStateTransition_StandQuick";
inline constexpr const char* kTransitionStrafe = "supportPinataActorStateTransition_Strafe";
inline constexpr const char* kTransitionStudy = "supportPinataActorStateTransition_Study";
inline constexpr const char* kTransitionTakeProp = "supportPinataActorStateTransition_TakeProp";
inline constexpr const char* kTransitionTalk = "supportPinataActorStateTransition_Talk";
inline constexpr const char* kTransitionTalkToRuffians = "supportPinataActorStateTransition_TalkToRuffians";
inline constexpr const char* kTransitionTaunt = "supportPinataActorStateTransition_Taunt";
inline constexpr const char* kTransitionTestAnim = "supportPinataActorStateTransition_TestAnim";
inline constexpr const char* kTransitionThrow = "supportPinataActorStateTransition_Throw";
inline constexpr const char* kTransitionTimeBomb = "supportPinataActorStateTransition_TimeBomb";
inline constexpr const char* kTransitionTinker = "supportPinataActorStateTransition_Tinker";
inline constexpr const char* kTransitionTiptoe = "supportPinataActorStateTransition_Tiptoe";
inline constexpr const char* kTransitionTouchPlant = "supportPinataActorStateTransition_TouchPlant";
inline constexpr const char* kTransitionVictory = "supportPinataActorStateTransition_Victory";
inline constexpr const char* kTransitionWagFinger = "supportPinataActorStateTransition_WagFinger";
inline constexpr const char* kTransitionWater = "supportPinataActorStateTransition_Water";
inline constexpr const char* kTransitionWave = "supportPinataActorStateTransition_Wave";
inline constexpr const char* kTransitionWeedMistake = "supportPinataActorStateTransition_WeedMistake";
inline constexpr const char* kTransitionWeedOk = "supportPinataActorStateTransition_WeedOk";

// The body flag a WaitForFlag goal waits on most (actorBodyFlagId_e names, 0x82BF6FD0).
inline constexpr const char* kBodyFlagIsStanding = "actorBodyFlagId_IsStanding";

// The bytes of a goal's transition name and of a flag's name in the goal data.
inline constexpr uint32_t kGoalTransitionSize = 64;
inline constexpr uint32_t kGoalFlagSize = 48;

inline actor::actorMindGoal_s* AddGoal(actor::actorMindInst_s* mind, uint32_t id) {
  return actor::actorMindGoalAdd(mind, id);
}

using actor::actorMindGoalAdd;

// A GoToStateUsingButtons goal (38) playing a state transition.
inline actor::actorMindGoal_s* AddTransitionGoal(actor::actorMindInst_s* mind, const char* transition) {
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_GoToStateUsingButtons);
  CopyName(GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(goal)->extra.transitionDb, kGoalTransitionSize, transition);
  return goal;
}

// A WaitForFlag goal (86) on a body flag and the value it waits for.
inline actor::actorMindGoal_s* AddWaitForBodyFlag(actor::actorMindInst_s* mind, const char* flag, int32_t value) {
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_WaitForFlag);
  auto* waitForFlag = GoalAs<actor::actorMindGoal_WaitForFlag_s>(goal);
  CopyName(waitForFlag->extra.flag, kGoalFlagSize, flag);
  waitForFlag->extra.value = value;
  return goal;
}

// The transition played, then a wait until the actor stands again: the end of most of the strategies' sub states.
inline void AddTransitionThenStand(actor::actorMindInst_s* mind, const char* transition) {
  AddTransitionGoal(mind, transition);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

// A Wait goal (85) of timeMin to timeMax seconds.
inline actor::actorMindGoal_s* AddWaitGoal(actor::actorMindInst_s* mind, float timeMin, float timeMax) {
  actor::actorMindGoal_s* goal = AddGoal(mind, actor::actorMindGoalId_Wait);
  auto* wait = GoalAs<actor::actorMindGoal_Wait_s>(goal);
  wait->extra.timeMin = timeMin;
  wait->extra.timeMax = timeMax;
  return goal;
}

// The context most strategies start from (the values their inlined context set up stores): walk or run with urgency
// 2, decelerating, no radius threshold, starting quickly, finishing when stationary, to a safe destination, obeying the
// no fly period and starting from a run. The caller changes what its move does differently.
inline entityStrategyPinataAnimalMoveContext_s* DefaultMoveContext(entityStrategyPinataAnimalMoveContext_s* context, entityStrategyPinataAnimalInst_s* strategy) {
  context->animalStrategy = strategy;
  context->moveMask = 1;
  context->urgency = 2.0f;
  context->decel = 1;
  context->isPlayerDirected = 0;
  context->allowClipping = 0;
  context->ignoreActorOccupancy = 0;
  context->radiusThreshold = -1.0f;
  context->isWillingToCrossBoundaries = 0;
  context->startMovingQuickly = 1;
  context->forceGardenRegion = 0;
  context->finishWhenStationary = 1;
  context->ignoreObstructions = 0;
  context->makeDestinationSafe = 1;
  context->useFrontPosition = 0;
  context->selectPointGrabFlags = 1;
  context->moveCloseWhenFail = 0;
  context->failIfCantMatchTargetMoveMode = 0;
  context->obeyNoFlyPeriod = 1;
  context->ignoreCloseEnoughCheck = 0;
  context->startFromRun = 1;
  return context;
}

}  // namespace detip::native::entity::strategy
