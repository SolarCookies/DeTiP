// actor_mind_tick, native: a mind's tick: its goals started and achieved in order (by the status each returns), and its
// memories aged and forgotten.

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_pending.h"
#include "game/actor/actor_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// A path object's flag the mind clears every tick.
constexpr uint32_t kPathObjectFlagMindTicked = 2;

constexpr int32_t kMaxGoalsPerTick = 100;

// actorMindGoal_Status_e.
enum : uint32_t {
  kStatusDone = 1,
  kStatusFailedStop = 3,
  kStatusAbort = 4,
  kStatusFinished = 5,
  kStatusRestart = 6,
  kStatusRestartKeep = 7,
};

// A goal from its link in the mind's goal list (each goal starts with it).
actorMindGoal_s* GoalOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<actorMindGoal_s*>(link);
}

actorMindGoal_s* FirstGoal(actorMindInst_s* mind) {
  return GoalOf(mind->_goal.sentinel.nextPtr);
}

// The goal taken out of the list: when it is the goal new ones go after, the one before it takes that place.
void RemoveGoal(actorMindInst_s* mind, actorMindGoal_s* goal) {
  ds::dsLinkedListNode_s* current = mind->_goal.current;
  if (current == &goal->link) {
    mind->_goal.current = current->prevPtr;
  }
  meRemoveGoal(mind, goal);
}

}  // namespace

// _actorMindTick(mind, pad): the actor's path object flag 2 cleared, the goals and the memories ticked, and the look
// at time advanced.
void _actorMindTick(actorMindInst_s* mind, pad::padInfo_s* pad) {
  scene::scenePathObject_s* path = *avatar::avatarInstGetPathObject(mind->actor);
  if (path != nullptr) {
    uint32_t* flags = scene::scenePathObjectGetFlags(path);
    *flags &= ~kPathObjectFlagMindTicked;
  }
  actorMindTickGoals(mind, pad);
  actorMindTickMemories(mind, pad);
  const float time = mind->_lookat.time;
  mind->_lookat.time = avatar::avatarInstGetTimerSecs(mind->actor) + time;
}
DETIP_NATIVE(sub_821BC9A8, _actorMindTick);

// actorMindTickGoals(mind, pad): up to 100 goals worked through in order. A goal not yet started is initialised by the
// mind's class (counted as started), and by its status stops the tick (3), clears the list (4), ends (5, the next goal
// follows), ends and restarts the list (6), or restarts the list (7); otherwise it is achieved: 4 clears the list, 1
// keeps it running and stops the tick, 7 restarts the list, anything else ends it (its status kept), then 6 restarts
// the list, 3 stops the tick, and others go on with the next goal. An achieved goal's time advances by the time step.
void actorMindTickGoals(actorMindInst_s* mind, [[maybe_unused]] pad::padInfo_s* pad) {
  int32_t count = 0;
  avatar::avatarInst_s* actor = mind->actor;
  actorMindGoal_s* goal = FirstGoal(mind);
  const actorMindFunc_s* funcs = FuncsOf<actorMindFunc_s>(AsObj(mind));
  const float step = avatar::avatarInstGetTimerSecs(actor);
  while (goal != nullptr) {
    ++count;
    actorMindGoal_s* current = goal;
    if (count > kMaxGoalsPerTick) {
      break;
    }
    if (goal->initialised == 0) {
      const uint32_t status = funcs->initialiseGoal(mind, goal);
      goal->initialised = static_cast<uint8_t>(goal->initialised + 1);
      bool achieve = true;
      switch (status) {
        case kStatusFailedStop:
          return;
        case kStatusAbort:
          actorMindGoalListClear(mind);
          return;
        case kStatusFinished:
          goal = GoalOf(goal->link.nextPtr);
          RemoveGoal(mind, current);
          achieve = false;
          break;
        case kStatusRestart:
          goal = FirstGoal(mind);
          RemoveGoal(mind, current);
          achieve = false;
          break;
        case kStatusRestartKeep:
          goal = FirstGoal(mind);
          achieve = false;
          break;
        default:
          break;
      }
      if (!achieve) {
        continue;
      }
    }
    const uint32_t status = funcs->achieveGoal(mind, goal);
    if (status == kStatusAbort) {
      mind->_goal.lastExitStatus = kStatusAbort;
      actorMindGoalListClear(mind);
      break;
    }
    goal->time += step;
    if (status == kStatusDone) {
      break;
    }
    if (status == kStatusRestartKeep) {
      goal = FirstGoal(mind);
      continue;
    }
    mind->_goal.lastExitStatus = status;
    goal = GoalOf(goal->link.nextPtr);
    RemoveGoal(mind, current);
    if (status == kStatusRestart) {
      goal = FirstGoal(mind);
      continue;
    }
    if (status == kStatusFailedStop) {
      break;
    }
  }
}
DETIP_NATIVE(sub_821BCA28, actorMindTickGoals);

// actorMindTickMemories(mind, pad): every memory's reaction time run down to 0; its time run down, the memory
// forgotten (taken out and freed) when it runs out; a memory kept counts its total time and the time since it was
// refreshed.
void actorMindTickMemories(actorMindInst_s* mind, [[maybe_unused]] pad::padInfo_s* pad) {
  avatar::avatarInst_s* actor = mind->actor;
  ds::dsLinkedListNode_s* link = mind->memoryListSentinel.nextPtr;
  const float step = avatar::avatarInstGetTimerSecs(actor);
  while (link != nullptr) {
    ds::dsLinkedListNode_s* next = link->nextPtr;
    actorMindMemory_s* memory = reinterpret_cast<actorMindMemory_s*>(link);
    float cooldown = memory->reactionTime;
    if (cooldown > 0.0f) {
      cooldown -= step;
      memory->reactionTime = cooldown;
      if (cooldown < 0.0f) {
        memory->reactionTime = 0.0f;
      }
    }
    float life = memory->time;
    bool forget = false;
    if (life > 0.0f) {
      life -= step;
      memory->time = life;
      forget = !(life > 0.0f);
    }
    if (forget) {
      ds::dsLinkedListNode_s* prev = link->prevPtr;
      memory->time = 0.0f;
      if (prev != nullptr) {
        prev->nextPtr = next;
      }
      ds::dsLinkedListNode_s* following = link->nextPtr;
      if (following != nullptr) {
        following->prevPtr = link->prevPtr;
      }
      link->prevPtr = nullptr;
      link->nextPtr = nullptr;
      gl::glMemFree(memory);
    } else {
      const float ageSeen = memory->timeSinceRefresh;
      memory->totalTime += step;
      memory->timeSinceRefresh = ageSeen + step;
    }
    link = next;
  }
}
DETIP_NATIVE(sub_821BCBC8, actorMindTickMemories);

}  // namespace detip::native::actor
