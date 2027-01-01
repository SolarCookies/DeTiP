// avatar_lookat, native: the scene look ats an avatar's locators offer (points others look at), inserted and removed
// with it.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::avatar {

namespace {

using namespace serialise;

constexpr uint16_t kLocatorLookAt = 3;  // the locator id of a look at point
constexpr uint32_t kLookAtAvatar = 1;   // the look at type meInsertLookAt is given

}  // namespace

// avatarLookAtSceneInsert(inst): a scene look at for every look at locator of the avatar's model, at that locator.
void avatarLookAtSceneInsert(avatarInst_s* inst) {
  Ptr<const db::dbLocatorUnit_s> unit = nullptr;
  for (;;) {
    const db::dbLocator_s* locators = inst->_model.locators;
    if (locators == nullptr || db::dbLocatorGetNextUnitWithId(locators, &unit, kLocatorLookAt) == 0) {
      return;
    }
    scene::sceneLookAt_s* lookAt = scene::meInsertLookAt(app::appSceneGetLookAts(inst->scene), inst, kLookAtAvatar);
    scene::sceneLookAtSetLocator(lookAt, unit);
    scene::sceneLookAtChangeOffset(lookAt, -1, nullptr);
  }
}
DETIP_NATIVE(sub_821E6BA0, avatarLookAtSceneInsert);

// avatarLookAtRemoveAll(inst): every scene look at of the avatar removed.
void avatarLookAtRemoveAll(avatarInst_s* inst) {
  ds::dsLinkedListNode_s* node = inst->_lookat.listSentinel.nextPtr;
  while (node != nullptr) {
    ds::dsLinkedListNode_s* next = node->nextPtr;
    scene::sceneLookAtRemove(scene::sceneLookAtFromAvatarNode(node), inst->scene);
    node = next;
  }
}
DETIP_NATIVE(sub_821E6C18, avatarLookAtRemoveAll);

// avatarLookAt_Serialise(stream, lookAt): the address of every look at in the avatar's list, as a loop.
int32_t avatarLookAt_Serialise(serialiseStream_s* stream, avatarLookAt_s* lookAt) {
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(avatarLookAt_s));
  ds::dsLinkedListNode_s* node = lookAt->listSentinel.nextPtr;
  stream->isSerialisingLoop = 1;
  while (node != nullptr) {
    serialiseStreamRW_AddressX(stream, scene::sceneLookAtFromAvatarNode(node), "avatarLookAt");
    node = node->nextPtr;
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_821E6C70, avatarLookAt_Serialise);

}  // namespace detip::native::avatar
