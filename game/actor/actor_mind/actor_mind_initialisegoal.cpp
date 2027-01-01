// actor_mind_initialisegoal, native: what the actor mind class does when a goal starts.

#include <cstdint>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_support.h"
#include "core/native.h"

namespace detip::native::actor {

// _actorMindInitialiseGoal(mind, goal): a Wait goal picks its time at random between its minimum and maximum and
// returns 2; any other goal returns 1. (Both carry on to the goal's first achieve; actor_mind_tick acts on 3 to 7.)
uint32_t _actorMindInitialiseGoal([[maybe_unused]] actorMindInst_s* mind, actorMindGoal_s* goal) {
  if (goal->id != actorMindGoalId_Wait) {
    return kGoalStatusProcessing;
  }
  auto* wait = reinterpret_cast<actorMindGoal_Wait_s*>(goal);
  const float unit = RandomUnit();
  const float low = wait->extra.timeMin;
  const float range = wait->extra.timeMax - low;
  wait->runtime.time = low + range * unit;
  return kGoalStatusAchieved;
}
DETIP_NATIVE(sub_821BB338, _actorMindInitialiseGoal);

}  // namespace detip::native::actor
