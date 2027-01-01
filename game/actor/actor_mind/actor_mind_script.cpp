// actor_mind_script, native: mind scripts: a script asset is a run of goals (each a goal type and its settings), added
// after the current goal or pushed in front of the list.
//
// The script asset is the native record actorMindScriptAsset_s (actor_mind_goal_types.h), filled by the actor goals
// loader from the installed json: each goal's settings are already its goal type's native extra structure, copied as
// they are into the new goal after its actorMindGoal_s part.

#include <cstring>

#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/actor/actor_mind_pending.h"
#include "game/asset/asset.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

// The goal's settings copied from the script goal (the original's inlined memcpy, its size the record's less its head).
void CopySettings(actorMindGoal_s* goal, const actorMindScriptGoal_s& scriptGoal) {
  if (scriptGoal.settingsBytes != 0) {
    std::memcpy(reinterpret_cast<uint8_t*>(goal) + sizeof(actorMindGoal_s), &scriptGoal.settings, scriptGoal.settingsBytes);
  }
}

// The script opened from the mind's script table, null when the script is not in the table or does not open.
const actorMindScriptAsset_s* OpenScript(actorMindInst_s* mind, const char* name) {
  const char* aid = actorMindScriptTableGetScriptAid(mind, name);
  if (aid == nullptr) {
    return nullptr;
  }
  return static_cast<const actorMindScriptAsset_s*>(asset::assetManOpen(aid));
}

}  // namespace

// actorMindScriptBegin(mind, name): the script's goals added in order after the current goal (each made current); 0
// when the script is not in the table or its asset does not open, else 1.
uint32_t actorMindScriptBegin(actorMindInst_s* mind, const char* name) {
  const actorMindScriptAsset_s* script = OpenScript(mind, name);
  if (script == nullptr) {
    return 0;
  }
  for (const actorMindScriptGoal_s& scriptGoal : script->goals) {
    actorMindGoal_s* goal = meAllocateAndInitialiseGoal(scriptGoal.id);
    ds::dsLinkedListNode_s* current = mind->_goal.current;
    ds::dsLinkedListNode_s* next = current->nextPtr;
    current->nextPtr = &goal->link;
    goal->link.prevPtr = current;
    goal->link.nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = &goal->link;
    }
    mind->_goal.current = &goal->link;
    CopySettings(goal, scriptGoal);
  }
  asset::assetManCloseData(script);
  return 1;
}
DETIP_NATIVE(sub_821BC7D0, actorMindScriptBegin);

// actorMindScriptPush(mind, name): the script's goals put in order in front of the goal list (the last one current
// when it ends the list); 0 when the script is not in the table or its asset does not open, else 1.
uint32_t actorMindScriptPush(actorMindInst_s* mind, const char* name) {
  const actorMindScriptAsset_s* script = OpenScript(mind, name);
  if (script == nullptr) {
    return 0;
  }
  ds::dsLinkedListNode_s* previous = &mind->_goal.sentinel;
  for (const actorMindScriptGoal_s& scriptGoal : script->goals) {
    actorMindGoal_s* goal = meAllocateAndInitialiseGoal(scriptGoal.id);
    ds::dsLinkedListNode_s* next = previous->nextPtr;
    previous->nextPtr = &goal->link;
    goal->link.prevPtr = previous;
    goal->link.nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = &goal->link;
    }
    if (goal->link.nextPtr == nullptr) {
      mind->_goal.current = &goal->link;
    }
    CopySettings(goal, scriptGoal);
    previous = &goal->link;
  }
  asset::assetManCloseData(script);
  return 1;
}
DETIP_NATIVE(sub_821BC8B0, actorMindScriptPush);

}  // namespace detip::native::actor
