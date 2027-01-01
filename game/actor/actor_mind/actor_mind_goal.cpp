// actor_mind_goal, native: a mind's goal list: goals made by id and added after the current one or at the head, a goal
// removed (released first when it needs it), and the list cleared.

#include <cstdint>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// A goal as the node of the mind's goal list it starts with, and back.
ds::dsLinkedListNode_s* LinkOf(actorMindGoal_s* goal) {
  return &goal->link;
}

actorMindGoal_s* GoalOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<actorMindGoal_s*>(link);
}

// The goal taken out of its list (its own links left as they are).
void Unlink(actorMindGoal_s* goal) {
  ds::dsLinkedListNode_s* prev = goal->link.prevPtr;
  if (prev != nullptr) {
    prev->nextPtr = goal->link.nextPtr;
  }
  ds::dsLinkedListNode_s* next = goal->link.nextPtr;
  if (next != nullptr) {
    next->prevPtr = goal->link.prevPtr;
  }
}

// Whether the goal holds a handle its release lets go of even when it never started.
bool HoldsHandle(uint32_t id) {
  return id == actorMindGoalId_SetPath || id == actorMindGoalId_LandAtTarget || id == actorMindGoalId_GenerateLandTarget || id == actorMindGoalId_FlyToDestination;
}

}  // namespace

// actorMindGoalAdd(mind, id) (IDA: rex_ai_actorMindGoalAdd): a goal of id made and added after the current goal, and
// made current; the goal. (As on the guest, a goal that could not be made is not tested for.)
actorMindGoal_s* actorMindGoalAdd(actorMindInst_s* mind, uint32_t id) {
  actorMindGoal_s* goal = meAllocateAndInitialiseGoal(id);
  ds::dsLinkedListNode_s* current = mind->_goal.current;
  ds::dsLinkedListNode_s* next = current->nextPtr;
  current->nextPtr = LinkOf(goal);
  goal->link.prevPtr = current;
  goal->link.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = LinkOf(goal);
  }
  mind->_goal.current = LinkOf(goal);
  return goal;
}
DETIP_NATIVE(sub_821BB0D8, actorMindGoalAdd);

// actorMindGoalAddToHead(mind, id) (IDA: rex_ai_actorMindGoalAddToHead): a goal of id made and put first (and made
// current when the list was empty); the goal.
actorMindGoal_s* actorMindGoalAddToHead(actorMindInst_s* mind, uint32_t id) {
  ds::dsLinkedListNode_s* head = &mind->_goal.sentinel;
  actorMindGoal_s* goal = meAllocateAndInitialiseGoal(id);
  ds::dsLinkedListNode_s* first = head->nextPtr;
  head->nextPtr = LinkOf(goal);
  goal->link.prevPtr = head;
  goal->link.nextPtr = first;
  if (first != nullptr) {
    first->prevPtr = LinkOf(goal);
  }
  if (mind->_goal.current == head) {
    mind->_goal.current = LinkOf(goal);
  }
  return goal;
}
DETIP_NATIVE(sub_821BB130, actorMindGoalAddToHead);

// meRemoveGoal(mind, goal) (IDA: rex_meRemoveGoal): the goal released by the mind's class (when it was initialised, or
// holds a handle), taken out of the list and freed.
void meRemoveGoal(actorMindInst_s* mind, actorMindGoal_s* goal) {
  if (goal->initialised != 0 || HoldsHandle(goal->id)) {
    FuncsOf<actorMindFunc_s>(AsObj(mind))->releaseGoal(mind, goal);
  }
  Unlink(goal);
  goal->link.prevPtr = nullptr;
  goal->link.nextPtr = nullptr;
  gl::glMemFree(goal);
}
DETIP_NATIVE(sub_821BB198, meRemoveGoal);

// actorMindGoalListClear(mind) (IDA: rex_actorMindGoalListClear): every goal unlinked and removed; the destination
// stack's index cleared and the head made current.
void actorMindGoalListClear(actorMindInst_s* mind) {
  ds::dsLinkedListNode_s* link = mind->_goal.sentinel.nextPtr;
  while (link != nullptr) {
    actorMindGoal_s* goal = GoalOf(link);
    ds::dsLinkedListNode_s* next = goal->link.nextPtr;
    Unlink(goal);
    goal->link.prevPtr = nullptr;
    goal->link.nextPtr = nullptr;
    meRemoveGoal(mind, goal);
    link = next;
  }
  mind->destinationPositionIndex = 0;
  mind->_goal.current = &mind->_goal.sentinel;
}
DETIP_NATIVE(sub_821BB248, actorMindGoalListClear);

// meAllocateAndInitialiseGoal(id): a cleared goal of id's size (its native structure's), its id set and its links
// cleared; null when out of memory.
actorMindGoal_s* meAllocateAndInitialiseGoal(uint32_t id) {
  auto* goal = static_cast<actorMindGoal_s*>(gl::glMemAllocCleared(kGoalSizes[id]));
  if (goal == nullptr) {
    return nullptr;
  }
  goal->id = id;
  goal->link.prevPtr = nullptr;
  goal->link.nextPtr = nullptr;
  return goal;
}
DETIP_NATIVE(sub_821BB2C8, meAllocateAndInitialiseGoal);

}  // namespace detip::native::actor
