#pragma once

// entity scenecontrol pinata fight, native: what the fight and fight audience files share: an actor's strategy, mind
// and body as the fight reaches them, the fight state question (message 470), the goals the fight hands its animals
// (a state transition, a wait for the animal to stand, a wait of some seconds) and the messages the fight sends and
// answers.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"

namespace detip::native::entity::scenecontrol {

// ---------------------------------------------------------------------------------------------------------------------
// An animal's parts
// ---------------------------------------------------------------------------------------------------------------------

// An animal's strategy (+2408), its entity pinata animal strategy.
inline entity::entityStrategyPinataAnimalInst_s* AnimalStrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

// An animal strategy as the actor strategy it starts with.
inline actor::actorStrategyInst_s* AsActorStrategy(entity::entityStrategyPinataAnimalInst_s* strategy) {
  return reinterpret_cast<actor::actorStrategyInst_s*>(strategy);
}

// An animal's mind (+2412).
inline actor::actorMindInst_s* MindOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->mind;
}

// An animal's body (+2416), as the actor body and as the pinata body it is.
inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->body;
}

inline pinataactor::pinataactorBodyInst_s* PinataBodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(BodyOf(avatar));
}

inline entity::entityBodyPinataInst_s* EntityBodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(BodyOf(avatar));
}

// The pinata body's flag bytes the fight reads and sets, by their byte (their guest offset less 0x410).
inline constexpr uint32_t kFlagCannotFight = 8;          // +0x418 the animal has no fight ability of its own
inline constexpr uint32_t kFlagAttacking = 20;           // +0x424
inline constexpr uint32_t kFlagAirborne = pinataactor::kFlagAirborne;  // +0x426 a beaten loser in the air takes the impact
inline constexpr uint32_t kFlagOutOfStance = 25;         // +0x429
inline constexpr uint32_t kFlagFightTaunted = 69;        // +0x455
inline constexpr uint32_t kFlagInFight = 91;             // +0x46B the animal is one of a fight's fighters
inline constexpr uint32_t kFlagFightResidency = 93;      // +0x46D
inline constexpr uint32_t kFlagOnStage = 99;             // +0x473
inline constexpr uint32_t kFlagFighting = 147;           // +0x4A3 in the fight's stance

inline uint8_t& BodyFlag(avatar::avatarInst_s* avatar, uint32_t flag) {
  return PinataBodyOf(avatar)->flags[flag];
}

// Whether the animal's mind has a goal (its goal list's first node, +168).
inline bool HasGoals(avatar::avatarInst_s* avatar) {
  return MindOf(avatar)->_goal.sentinel.nextPtr != nullptr;
}

// The animal's size: its body's radius times its scale (+184 of the body's actor).
inline float BodySize(actor::actorBodyInst_s* body) {
  return body->actor->scale.z * body->radius;
}

// ---------------------------------------------------------------------------------------------------------------------
// Goals
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr const char* kTransitionCheer = "supportPinataActorStateTransition_Cheer";              // 0x820D62C8
inline constexpr const char* kTransitionDisappoint = "supportPinataActorStateTransition_Disappoint";    // 0x820D6B48
inline constexpr const char* kTransitionFight = "supportPinataActorStateTransition_Fight";              // 0x820D6F48
inline constexpr const char* kTransitionImpact = "supportPinataActorStateTransition_Impact";            // 0x820D7848
inline constexpr const char* kTransitionPopState = "supportPinataActorStateTransition_PopState";        // 0x820D85C8
inline constexpr const char* kTransitionStrafe = "supportPinataActorStateTransition_Strafe";           // 0x820D9248
inline constexpr const char* kTransitionTaunt = "supportPinataActorStateTransition_Taunt";             // 0x820D9548
inline constexpr const char* kFlagIsStanding = "actorBodyFlagId_IsStanding";                           // the body flag names (0x82BF6FD0) +200

// A goal as the goal type it is.
template <typename Goal>
inline Goal* AsGoal(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// A state transition goal (38) of the named transition (a 64 byte name) added to the mind.
inline void AddTransitionGoal(actor::actorMindInst_s* mind, const char* transition) {
  auto* goal = AsGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, transition);
}

// A goal (86) that waits for the animal to stand (its flag, the value 1).
inline void AddWaitForStandingGoal(actor::actorMindInst_s* mind) {
  auto* wait = AsGoal<actor::actorMindGoal_WaitForFlag_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_WaitForFlag));
  CopyName(wait->extra.flag, kFlagIsStanding);
  wait->extra.value = 1;
}

// A wait goal (85) of timeMin to timeMax seconds.
inline void AddWaitGoal(actor::actorMindInst_s* mind, float timeMin, float timeMax) {
  auto* wait = AsGoal<actor::actorMindGoal_Wait_s>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_Wait));
  wait->extra.timeMin = timeMin;
  wait->extra.timeMax = timeMax;
}

// ---------------------------------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kMsgFightState = 470;  // answered with the fighter's fight state

// A message carrying one word or object.
struct fightMsgValue_s {
  obj::objMsg_s header;
  int32_t value;
};

struct fightMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// A message carrying two avatars (the fight started, 331; the fighters shown to the ui, 238).
struct fightMsgPair_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> first;
  Ptr<avatar::avatarInst_s> second;
};

// A fighter's fight state as it answers message 470.
inline int32_t AskFightState(avatar::avatarInst_s* fighter) {
  fightMsgValue_s msg;
  obj::objMsgInit(&msg.header, kMsgFightState);
  msg.value = 0;
  SendMsg(actor::AsObj(fighter), &msg.header);
  return msg.value;
}

// The fighter of slot `index` (0 or 1).
inline avatar::avatarInst_s* Fighter(entitySceneControlPinataFight2Inst_s* inst, uint32_t index) {
  return inst->fighter[index].actor;
}

// The avatar of the fighter a result field (the winner's or the loser's index) names, read afresh as the original does.
inline avatar::avatarInst_s* FighterNamedBy(entitySceneControlPinataFight2Inst_s* inst, uint32_t index) {
  return inst->fighter[index].actor;
}

// The fight's scene step and controller part.
inline scene::sceneControlObjInst_s* AsControl(entitySceneControlPinataFight2Inst_s* inst) {
  return &inst->base;
}

// A scene controller as the avatar the strategy's controller word and the character events hold it as (the original
// keeps any object's address there).
inline avatar::avatarInst_s* ControllerAsAvatar(scene::sceneControlObjInst_s* inst) {
  return reinterpret_cast<avatar::avatarInst_s*>(inst);
}

}  // namespace detip::native::entity::scenecontrol
