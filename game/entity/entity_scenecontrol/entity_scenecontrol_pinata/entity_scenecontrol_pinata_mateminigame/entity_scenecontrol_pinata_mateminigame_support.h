#pragma once

// entity_scenecontrol_pinata_mateminigame, native: what the mini game's files repeat inline: the maze's objects, the
// app scene units searched by id, the goals put on an animal's mind (a state transition, a wait for a body flag, a goal
// before the current one) and a cue played once in the ui system's scene.

#include <cstdint>

#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol::mateminigame {

// The mate controller's uid the mini game reports to.
inline const obj::gameIdComplete_s* MateUid(const entitySceneControlPinataMateMiniGameInst_s* inst) {
  return &inst->mateKey;
}

// The maze's objects, first and one past the last (the blocks of its dsList2).
inline support::supportPinataMateMiniGameLoather_s* LoathersBegin(support::supportPinataMateMiniGame_s* maze) {
  return reinterpret_cast<support::supportPinataMateMiniGameLoather_s*>(maze->loathers.base.get());
}

inline support::supportPinataMateMiniGameLoather_s* LoathersEnd(support::supportPinataMateMiniGame_s* maze) {
  return reinterpret_cast<support::supportPinataMateMiniGameLoather_s*>(maze->loathers.top.get());
}

// The inlined scene table search: the first app scene unit whose id is `id`, -1 when none.
inline int32_t FindSceneUnit(int32_t id) {
  for (uint32_t unit = 0; unit < 5; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == id) {
      return static_cast<int32_t>(unit);
    }
  }
  return -1;
}

// The scene of the first app scene unit with the id (1 the garden), null when there is none.
inline app::appScene_s* FindScene(int32_t id) {
  const int32_t unit = FindSceneUnit(id);
  return unit >= 0 ? app::appSceneWorkspaceGetUnitScene(static_cast<uint32_t>(unit)) : nullptr;
}

// A state transition goal added to the mind (goal 38, the transition's name in its 64 characters).
inline void AddTransitionGoal(actor::actorMindInst_s* mind, const char* transition) {
  auto* const goal = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_GoToStateUsingButtons));
  CopyName(goal->extra.transitionDb, transition);
}

// A wait for a body flag added to the mind (goal 86, the flag's name in its 48 characters, the value 1).
inline void AddWaitForFlagGoal(actor::actorMindInst_s* mind, const char* flag) {
  auto* const wait = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_WaitForFlag));
  CopyName(wait->extra.flag, flag);
  wait->extra.value = 1;
}

// The inlined goal list insert after meAllocateAndInitialiseGoal: the new goal goes in after the mind's current goal
// and becomes the current one.
inline actor::actorMindGoal_s* PushGoal(actor::actorMindInst_s* mind, uint32_t id) {
  actor::actorMindGoal_s* const goal = actor::meAllocateAndInitialiseGoal(id);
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
  return goal;
}

// Whether the mind has a goal (its list's first, mind +168).
inline bool MindBusy(const actor::actorMindInst_s* mind) {
  return mind->_goal.sentinel.nextPtr.get() != nullptr;
}

// A cue played once in the ui system's scene, its token from its name.
inline void PlayUiCue(const char* cue) {
  app::appScene_s* const scene = ui::uiXuiSystemGetSceneWorkspace(ui::uiSystemInstGetXuiSystem(), 0);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}

}  // namespace detip::native::entity::scenecontrol::mateminigame
