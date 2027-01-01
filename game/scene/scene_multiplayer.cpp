// scene_multiplayer, native: the pads that play in a multiplayer scene.

#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr const char* kMultiFormat = "%s (Multi)";

}  // namespace

// sceneMultiplayerAddPad(multiplayerWorkspace, pad, name): pad joins the end of the scene's pads, and is given the next
// pad index when it has none. The first pad names the pad manager entry "<name> (Multi)" and pushes it once.
void sceneMultiplayerAddPad(sceneMultiplayerWorkspace_s* multiplayerWorkspace, pad::padInfo_s* pad, const char* name) {
  if (multiplayerWorkspace->numPads == 0) {
    libcmt::sprintf_s(multiplayerWorkspace->name, sizeof(multiplayerWorkspace->name), kMultiFormat, name);
    if (multiplayerWorkspace->pushed == 0) {
      pad::padManagerPush(multiplayerWorkspace->pads, multiplayerWorkspace->name);
      multiplayerWorkspace->pushed = 1;
    }
  }
  ds::dsLinkedListNode_s* tail = pad::padInfoGetNode(multiplayerWorkspace->pads);
  while (tail->nextPtr != nullptr) {
    tail = tail->nextPtr;
  }
  ds::dsLinkedListNode_s* const node = pad::padInfoGetNode(pad);
  tail->nextPtr = node;
  node->prevPtr = tail;
  node->nextPtr = nullptr;
  if (pad::padInfoGetPadIndex(pad) == -1) {
    pad::padInfoSetPadIndex(pad, multiplayerWorkspace->numPads);
  }
  ++multiplayerWorkspace->numPads;
}
DETIP_NATIVE(sub_822548F8, sceneMultiplayerAddPad);

// sceneMultiplayerRemovePad(multiplayerWorkspace, pad): pad unlinked; the last pad pops the pad manager entry.
void sceneMultiplayerRemovePad(sceneMultiplayerWorkspace_s* multiplayerWorkspace, pad::padInfo_s* pad) {
  ds::dsLinkedListNode_s* const node = pad::padInfoGetNode(pad);
  if (node->prevPtr != nullptr) {
    node->prevPtr->nextPtr = node->nextPtr;
  }
  if (node->nextPtr != nullptr) {
    node->nextPtr->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
  if (multiplayerWorkspace->numPads == 1 && multiplayerWorkspace->pushed != 0) {
    pad::padManagerPop(multiplayerWorkspace->pads);
    multiplayerWorkspace->pushed = 0;
  }
  --multiplayerWorkspace->numPads;
}
DETIP_NATIVE(sub_822549C8, sceneMultiplayerRemovePad);

}  // namespace detip::native::scene
