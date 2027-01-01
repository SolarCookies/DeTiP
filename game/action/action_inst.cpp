// action_inst, native: the serialisation of an actor's actions (stage 1 game/action/action_inst.cpp): an action (its
// command, trigger and two flags), the action of each pad button, the interface's list per context, and the
// abilities, a canDo flag per action command. Every list entry is a registered structure of its own, named after its
// button, context or command.

#include "game/action/action_inst.h"

#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::action {

namespace {

using serialise::serialiseStream_s;

}  // namespace

// actionAbilitiesEntry_Serialise(stream, entry): an ability entry, its canDo flag. Returns 1.
int32_t actionAbilitiesEntry_Serialise(serialiseStream_s* stream, actionAbilitiesEntry_s* entry) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(actionAbilitiesEntry_s));
  RWBool(stream, &entry->canDo, "canDo");
  return 1;
}
DETIP_NATIVE(sub_822A9CA8, actionAbilitiesEntry_Serialise);

// actionInst_Serialise(stream, inst): an action: its command and trigger (enums, whose results the stream's success
// does not keep), then its enabled and modified flags. Returns 1.
int32_t actionInst_Serialise(serialiseStream_s* stream, actionInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(actionInst_s));
  RWIntLeaveSuccess(stream, &inst->command, "command");
  RWIntLeaveSuccess(stream, &inst->trigger, "trigger");
  RWBool(stream, &inst->enabled, "enabled");
  RWBool(stream, &inst->modified, "modified");
  return 1;
}
DETIP_NATIVE(sub_822A8998, actionInst_Serialise);

// actionList_Serialise(stream, list): the action of each pad button as a registered structure. Returns 1.
int32_t actionList_Serialise(serialiseStream_s* stream, actionList_s* list) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(actionList_s));
  for (uint32_t button = 0; button < kActionButtons; ++button) {
    RWStructure(stream, &list->actions[button], kActionButtonNames[button], kTypeIdActionInst, 1, actionInst_Serialise);
  }
  return 1;
}
DETIP_NATIVE(sub_822A8B08, actionList_Serialise);

// actionInterface_Serialise(stream, actions): the action list of each context as a registered structure. Returns 1.
int32_t actionInterface_Serialise(serialiseStream_s* stream, uint8_t* actions) {
  using namespace serialise;
  actionInterface_s* const actionInterface = reinterpret_cast<actionInterface_s*>(actions);
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(actionInterface_s));
  for (uint32_t context = 0; context < kActionContexts; ++context) {
    RWStructure(stream, &actionInterface->lists[context], kActionContextNames[context], kTypeIdActionList, 1, actionList_Serialise);
  }
  return 1;
}
DETIP_NATIVE(sub_822A9250, actionInterface_Serialise);

// actionAbilities_Serialise(stream, abilities): the entry of every action command as a registered structure, in the
// order of the commands. The original writes the 220 entries out one by one, cleaning up a failed one in line up to
// the 200th and through serialiseStreamRW_Failed after it, the same steps. Returns 1.
int32_t actionAbilities_Serialise(serialiseStream_s* stream, uint32_t* abilities) {
  using namespace serialise;
  actionAbilities_s* const table = reinterpret_cast<actionAbilities_s*>(abilities);
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(actionAbilities_s));
  for (uint32_t command = 0; command < kActionCommands; ++command) {
    RWStructure(stream, &table->entries[command], kActionCommandNames[command], kTypeIdActionAbilitiesEntry, 1, actionAbilitiesEntry_Serialise);
  }
  return 1;
}
DETIP_NATIVE(sub_822A9D40, actionAbilities_Serialise);

}  // namespace detip::native::action
