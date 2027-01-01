#pragma once

// entity mind pinata basic, native: what the native basic pinata mind and pad control mind files share: a goal as its
// own type, the pinata body of a mind's actor, the body's current path and the go to state goal the original adds
// inline (supportPinataActorMindGoalAdd_GoToStateX).

#include <cstdint>
#include <cstring>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_basic/entity_mind_pinata_basic_pending.h"
#include "game/entity/entity_support.h"

namespace detip::native::entity::basic {

// actorMindGoal_Status_e.
inline constexpr uint32_t kStatusProcessing = 1;
inline constexpr uint32_t kStatusAchieved = 2;
inline constexpr uint32_t kStatusAchievedAbort = 3;
inline constexpr uint32_t kStatusFailed = 5;
inline constexpr uint32_t kStatusRestart = 6;
inline constexpr uint32_t kStatusPushedGoals = 7;

// The bytes of a go to state goal's transition name (its extra) and of a transition's name in the support module's
// table.
inline constexpr uint32_t kGoalTransitionNameSize = 64;

// A goal as the goal type it is.
template <typename Goal>
inline Goal* GoalAs(actor::actorMindGoal_s* goal) {
  return reinterpret_cast<Goal*>(goal);
}

// The actor's body as the pinata body it is.
inline entityBodyPinataInst_s* MindBody(actor::actorMindInst_s* mind) {
  return EntityPinataBodyOf(actor::ActorOf(mind->actor)->body.get());
}

// strncpy_s(dst, size, src, size - 1), as the original calls it: at most size - 1 characters, then a terminator.
inline void CopyName(char* dst, uint32_t size, const char* src) {
  const size_t length = strnlen(src, size - 1);
  std::memcpy(dst, src, length);
  dst[length] = '\0';
}

// supportPinataActorMindGoalAdd_GoToStateX, inlined: a go to state goal at the head of the mind's goals, its
// transition's name copied in.
inline actor::actorMindGoal_GoToStateUsingButtons_s* AddGoToStateGoal(actor::actorMindInst_s* mind, uint32_t transition) {
  auto* goal = GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, kGoalTransitionNameSize, support::supportPinataActorStateTransitionGetName(transition));
  return goal;
}

// The body's path stack (a dsList2_s of entityBodyPinataPath_s): its top entry, null when empty.
inline entityBodyPinataPath_s* PathTop(entityBodyPinataInst_s* body) {
  ds::dsList2_s& paths = body->pathList;
  if (paths.top == paths.base) {
    return nullptr;
  }
  return reinterpret_cast<entityBodyPinataPath_s*>(paths.top.get() - paths.blockSize);
}

}  // namespace detip::native::entity::basic
