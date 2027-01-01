// game_notify, native: system notifications handed to the callbacks registered for their message ids (stage 1
// game/game/game_notify.cpp).

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/game/game.h"
#include "game/game/game_pending.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::game {

gameNotifyWorkspace_s* gameNotifyGetWorkspace() {
  static gameNotifyWorkspace_s* workspace = New<gameNotifyWorkspace_s>();
  return workspace;
}

// gameNotifyTick(): every listener's notifications drained, each callback registered for the message id called with
// it (its userData set to the callback's context).
void gameNotifyTick() {
  gameNotifyData_s data;
  for (gameNotifyWorkUnit_s& unit : gameNotifyGetWorkspace()->units) {
    if (unit.handle == 0) {
      continue;
    }
    data.data = 0;
    data.identifier = 0;
    while (platform::NotifyGetNext(unit.handle, 0, &data.identifier, &data.data) != 0) {
      for (ds::dsLinkedListNode_s* node = unit.requestListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
        const auto* request = reinterpret_cast<const gameNotifyNode_s*>(node);
        if (request->msgFilter == data.identifier) {
          data.userData = request->userData;
          request->callback(&data);
        }
      }
      data.data = 0;
      data.identifier = 0;
    }
  }
}
DETIP_NATIVE(sub_82222B10, gameNotifyTick);

// gameNotifyCallbackInit(node, type, msgFilter, callback, userData): a new callback for the message on the listener of
// the type, appended to its list; *node is the new callback.
void gameNotifyCallbackInit(Ptr<gameNotifyNode_s>* node, uint32_t type, uint32_t msgFilter, gameNotifyDataFunc callback, void* userData) {
  auto* request = static_cast<gameNotifyNode_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(gameNotifyNode_s))));
  *node = request;
  request->node.prevPtr = nullptr;
  request->node.nextPtr = nullptr;
  ds::dsLinkedListNode_s* tail = &gameNotifyGetWorkspace()->units[type].requestListSentinel;
  while (tail->nextPtr != nullptr) {
    tail = tail->nextPtr;
  }
  gameNotifyNode_s* added = *node;
  tail->nextPtr = &added->node;
  added->node.prevPtr = tail;
  added->node.nextPtr = nullptr;
  added->callback = callback;
  added->msgFilter = msgFilter;
  added->userData = userData;
}
DETIP_NATIVE(sub_82222BD8, gameNotifyCallbackInit);

// The fields the frontend reads inline (native only): a node's link and the context a notification brings.
ds::dsLinkedListNode_s* gameNotifyNodeGetLink(gameNotifyNode_s* node) {
  return &node->node;
}

void* gameNotifyDataGetContext(const gameNotifyData_s* data) {
  return data->userData;
}

}  // namespace detip::native::game
