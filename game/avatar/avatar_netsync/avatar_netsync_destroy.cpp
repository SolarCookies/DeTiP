// avatar_netsync_destroy, native: an avatar's destroy message: whether an explosion removed it, and the removal on the
// other box.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/obj/obj.h"

namespace detip::native::avatar {

using namespace netsync;
namespace online = platform::online;

// _avatarNetSyncDestroyPack(inst, buffer, offset): the explosion flag written at *offset, which is advanced past it.
void _avatarNetSyncDestroyPack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const uint32_t exploded = static_cast<uint32_t>(AsAvatar(inst)->_fx.didExplosionLeadToItsRemoval);
  netPackInst_s* pack = &avatarNetSyncGetWorkspace()->destroyPack;
  online::netPackInstCompressTo(pack, buffer, &exploded, 0, *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_821EA7D0, _avatarNetSyncDestroyPack);

// _avatarNetSyncDestroyUnpack(inst, params, buffer, offset): the explosion flag read into the destroy params.
void _avatarNetSyncDestroyUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  avatarNetSyncDestroyParams_s* destroy = reinterpret_cast<avatarNetSyncDestroyParams_s*>(params);
  netPackInst_s* pack = &avatarNetSyncGetWorkspace()->destroyPack;
  online::netPackInstCompressFrom(pack, buffer, &destroy->exploded, 0, *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_821EA838, _avatarNetSyncDestroyUnpack);

// _avatarNetSyncDestroyExecute(inst, params): the avatar exploded when the message says so, then removed with its
// children from its scene (unless it already waits to be deleted), or deleted outright outside a scene.
obj::objInst_s* _avatarNetSyncDestroyExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  avatarInst_s* avatar = AsAvatar(inst);
  if (reinterpret_cast<const avatarNetSyncDestroyParams_s*>(params)->exploded != 0) {
    support::supportAvatarFxExplode(avatar);
  }
  if (avatar->scene == nullptr) {
    obj::objFactoryDeleteInst(inst);
  } else if (avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  return inst;
}
DETIP_NATIVE(sub_821EA8A0, _avatarNetSyncDestroyExecute);

// _avatarNetSyncDestroyGetInitialSizeInBits(inst): the bits of the destroy message.
uint32_t _avatarNetSyncDestroyGetInitialSizeInBits(const obj::objInst_s* inst) {
  return avatarNetSyncGetWorkspace()->destroyPack.sizeInBits;
}
DETIP_NATIVE(sub_821EA918, _avatarNetSyncDestroyGetInitialSizeInBits);

}  // namespace detip::native::avatar
