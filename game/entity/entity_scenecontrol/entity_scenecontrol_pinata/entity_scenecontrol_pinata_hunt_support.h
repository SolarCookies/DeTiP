#pragma once

// entity scenecontrol pinata hunt and attack, native: what the attack and hunt scene controllers share beyond
// entity_scenecontrol_pinata_common.h: an animal's strategy, mind and bodies, its pinata body flags by their byte, the
// goals the controllers make and name, the timers they count down, the random draws and the distances they inline,
// and the hunt fields of the stats records.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunt_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::entity::scenecontrol::hunt {

namespace fpu = ml::fpu;

// The pinata body flags the controllers read and set, by their byte in pinataactorBodyInst_s.flags (their guest offset
// less 0x410).
inline constexpr uint32_t kFlagScared = 5;           // +1045 the prey was scared off
inline constexpr uint32_t kFlagHuntedSick = 8;       // +1048
inline constexpr uint32_t kFlagForcedAttack = 20;    // +1060 the fighter attacks this round whatever the chance
inline constexpr uint32_t kFlagAirborne = 22;        // +1062 off the ground
inline constexpr uint32_t kFlagTaunted = 69;         // +1109
inline constexpr uint32_t kFlagPoisoned = 82;        // +1122
inline constexpr uint32_t kFlagHunted = 83;          // +1123 the animal is being hunted
inline constexpr uint32_t kFlagFighting = 91;        // +1131
inline constexpr uint32_t kFlagAtStage = 99;         // +1139 the fighter stands at its place on the stage
inline constexpr uint32_t kFlagUnavailable = 118;    // +1158
inline constexpr uint32_t kFlagHelperLeaving = 119;  // +1159
inline constexpr uint32_t kFlagHelperDone = 145;     // +1185
inline constexpr uint32_t kFlagInFight = 147;        // +1187

// The goals the controllers add (actorMindGoalId_e).
inline constexpr uint32_t kGoalGetStanding = actor::actorMindGoalId_GetStanding;                // 35
inline constexpr uint32_t kGoalGetStandingQuick = actor::actorMindGoalId_GetStandingQuick;      // 36
inline constexpr uint32_t kGoalTransition = actor::actorMindGoalId_GoToStateUsingButtons;       // 38
inline constexpr uint32_t kGoalLandAnywhere = actor::actorMindGoalId_LandAnywhere;              // 43
inline constexpr uint32_t kGoalLandImmediately = actor::actorMindGoalId_LandImmediately;        // 46
inline constexpr uint32_t kGoalSetDestination = actor::actorMindGoalId_SetDestinationToPoint;   // 65
inline constexpr uint32_t kGoalTurnToFacePoint = actor::actorMindGoalId_TurnToFacePoint;        // 83
inline constexpr uint32_t kGoalWaitForFlag = actor::actorMindGoalId_WaitForFlag;                // 86
inline constexpr uint32_t kGoalWalkTo = actor::actorMindGoalId_WalkToDestinationSurfaceAware;   // 93

// The body flag a wait goal waits for (g_actorBodyFlagIdNames +200).
inline constexpr const char* kFlagIsStanding = "actorBodyFlagId_IsStanding";

// An animal's strategy, mind and bodies (avatar +2408, +2412, +2416).
inline entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

inline actor::actorMindInst_s* Mind(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->mind;
}

inline actor::actorBodyInst_s* Body(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->body;
}

inline pinataactor::pinataactorBodyInst_s* PinataBody(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(Body(avatar));
}

inline entityBodyPinataInst_s* EntityBody(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityBodyPinataInst_s*>(Body(avatar));
}

inline entityBodyPinataAnimalInst_s* AnimalBody(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityBodyPinataAnimalInst_s*>(Body(avatar));
}

// A pinata body flag of the animal.
inline uint8_t& BodyFlag(avatar::avatarInst_s* avatar, uint32_t flag) {
  return PinataBody(avatar)->flags[flag];
}

// The strategy an animal's mind runs for (the mind's actor, +104).
inline avatar::avatarInst_s* MindActor(actor::actorMindInst_s* mind) {
  return mind->actor;
}

// Whether a mind has a goal (its current goal, +168, set).
inline bool HasGoal(const actor::actorMindInst_s* mind) {
  return mind->_goal.sentinel.nextPtr.get() != nullptr;
}

// The surfaces an avatar's path searches may cross: its path object's A* instance's (avatar +908, +32, then +52).
inline const astar::aStarSurfaceTable_s* SurfaceTable(avatar::avatarInst_s* avatar) {
  return &scene::scenePathObjectGetAStarInstance(avatar->_pathObject.pathObject)->surfaces;
}

// A goal as its type.
template <typename Goal>
inline Goal* AsGoal(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// A transition goal (38) playing `transition`.
inline actor::actorMindGoal_GoToStateUsingButtons_s* AddTransition(actor::actorMindInst_s* mind, const char* transition) {
  auto* goal = AsGoal<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAdd(mind, kGoalTransition));
  CopyName(goal->extra.transitionDb, transition);
  return goal;
}

// A wait (goal 86) until the animal stands again.
inline void AddWaitForStanding(actor::actorMindInst_s* mind) {
  auto* wait = AsGoal<actor::actorMindGoal_WaitForFlag_s>(actor::actorMindGoalAdd(mind, kGoalWaitForFlag));
  CopyName(wait->extra.flag, kFlagIsStanding);
  wait->extra.value = 1;
}

// A transition goal playing `transition`, then a wait until the animal stands again.
inline void AddTransitionThenStand(actor::actorMindInst_s* mind, const char* transition) {
  AddTransition(mind, transition);
  AddWaitForStanding(mind);
}

// A goal linked in after the mind's current goal (+176) and made the current one.
inline void InsertGoal(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal) {
  ds::dsLinkedListNode_s* const node = &goal->link;
  ds::dsLinkedListNode_s* const head = mind->_goal.current;
  ds::dsLinkedListNode_s* const next = head->nextPtr;
  head->nextPtr = node;
  node->prevPtr = head;
  node->nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = node;
  }
  mind->_goal.current = node;
}

// actorMindGoalAlloc, inlined: a cleared goal of the type, unlinked. The original goes on with a null goal when out of
// memory, as this does.
template <typename Goal>
inline Goal* AllocGoal(uint32_t type) {
  auto* goal = static_cast<actor::actorMindGoal_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(Goal))));
  if (goal == nullptr) {
    return nullptr;
  }
  goal->id = type;
  goal->link.prevPtr = nullptr;
  goal->link.nextPtr = nullptr;
  return reinterpret_cast<Goal*>(goal);
}

// A timer counted down by a step and held at zero (fsel: a NaN stays). The new value.
inline float CountDown(float& timer, float step) {
  const float left = timer - step;
  timer = std::max(left, 0.0f);
  return timer;
}

using ml::NextRandomSeed;
using ml::RandomUnit;

// The hunt's own stats blocks of an avatar (its stats record +1956 and +2024; the original adds the offsets to the
// record of the avatar's juice stats unit, +2768, whatever it is).
inline const entityScenePinataHuntHunterStats_s* HunterStats(avatar::avatarInst_s* avatar) {
  return stats::statsCommonGetHuntHunter(ActorStats(avatar));
}

inline const entityScenePinataHuntPreyStats_s* PreyStats(avatar::avatarInst_s* avatar) {
  return stats::statsCommonGetHuntPrey(ActorStats(avatar));
}

}  // namespace detip::native::entity::scenecontrol::hunt
