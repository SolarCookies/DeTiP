// game_id_patchup, native: tasks waiting for the object that owns a game id (stage 1
// game/game/game_id/game_id_patchup.cpp), run by gameIdMasterTick until the owner turns up or the task times out.

#include <cstdint>

#include "core/native.h"
#include "game/game/game.h"
#include "game/game/game_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::game {

namespace {

constexpr float kTaskTimeout = 60.0f;   // 0x821611C0
constexpr float kRequestPeriod = 5.0f;  // 0x820E6E90

}  // namespace

// gameIdPatchupAddTask(id, slot, callback, userData): a new task waiting 60 seconds for the owner of the id, asking
// for it every 5 seconds.
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData) {
  auto* task = static_cast<gameIdPatchupTask_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(gameIdPatchupTask_s))));
  if (&task->idToMatch != id) {
    CopyGameIdComplete(&task->idToMatch, id);
  }
  task->matchedObj = slot;
  task->onPatchupCallback = callback;
  task->onPatchupCallbackContext = userData;
  task->timeout = kTaskTimeout;
  task->requestTimer = kRequestPeriod;
  LinkAfterFirst(&gameIdGetPatchup()->taskList, &task->listNode);
  return task;
}
DETIP_NATIVE(sub_82221B28, gameIdPatchupAddTask);

// gameIdPatchupCancelTask(task): the task removed and freed. The original returns whether the last task of the list
// was it (so false when it was found anywhere but at the end); every caller ignores it.
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task) {
  ds::dsLinkedListNode_s* node = gameIdGetPatchup()->taskList.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    if (node == &task->listNode) {
      Unlink(node);
      gl::glMemFree(node);
    }
    node = next;
  }
}
DETIP_NATIVE(sub_82221C28, gameIdPatchupCancelTask);

// meGameIdPatchupRemoveTaskThorough(context): every task with that callback context removed and freed. Whether any
// was. (The callers' declaration names the context an avatar.)
int32_t meGameIdPatchupRemoveTaskThorough(avatar::avatarInst_s* avatar) {
  int32_t removed = 0;
  ds::dsLinkedListNode_s* node = gameIdGetPatchup()->taskList.nextPtr;
  while (node != nullptr) {
    auto* task = reinterpret_cast<gameIdPatchupTask_s*>(node);
    ds::dsLinkedListNode_s* next = task->listNode.nextPtr;
    if (task->onPatchupCallbackContext.get() == static_cast<void*>(avatar)) {
      Unlink(node);
      gl::glMemFree(node);
      removed = 1;
    }
    node = next;
  }
  return removed;
}
DETIP_NATIVE(sub_82221CC8, meGameIdPatchupRemoveTaskThorough);

}  // namespace detip::native::game
