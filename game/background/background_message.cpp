// background_message, native: a background's message handler.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/background/background.h"
#include "game/ds/ds_tree.h"

namespace detip::native::background {

namespace {

// The messages a background answers itself: two take it out of the scene (off the draw lists and the scene's tick
// tree, its deflect surfaces cleared), two it swallows without passing them on.
constexpr uint32_t kMsgSetScene = 44;
constexpr uint32_t kMsgLeaveScene = 173;
constexpr uint32_t kMsgIgnoredA = 122;
constexpr uint32_t kMsgIgnoredB = 179;

}  // namespace

// _backgroundMessageHandler(inst, msg): every message goes to the avatar handler, except 122 and 179, which are
// dropped; after 44 and 173 the background also leaves the draw lists and the tick tree. Returns the avatar handler's
// answer; 0 for a dropped message and after leaving the tree (the original leaves the instance's address and the tree
// removal's answer in r3 there).
uint32_t _backgroundMessageHandler(avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgIgnoredA || id == kMsgIgnoredB) {
    return 0;
  }
  const uint32_t handled = avatar::_avatarMessageHandler(inst, msg);
  if (id != kMsgSetScene && id != kMsgLeaveScene) {
    return handled;
  }
  avatar::avatarDrawRemoveFromLists(inst, 0);
  inst->_deflect.surfaceMask = 0;
  ds::dsTreeNodeRemove(&inst->tickTreeNode);
  return 0;
}
DETIP_NATIVE(sub_821EFEF0, _backgroundMessageHandler);

}  // namespace detip::native::background
