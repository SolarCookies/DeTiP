// avatar_netsync_docreate, native: an avatar's version 1 create message: the app scene type of its scene, its position
// (x, y and z each as a field of the position pack) and its rotation, all at bit indices of the one pack instance.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"

namespace detip::native::avatar {

using namespace netsync;
namespace online = platform::online;

namespace {

// The version 1 pack's entries: the scene type, the position and the rotation.
constexpr uint32_t kEntryPosition = 1;
constexpr uint32_t kEntryRotation = 2;

// The scene types that fit the message; a larger one is sent as 1.
constexpr uint32_t kSceneTypes = 32;
constexpr uint32_t kSceneTypeFallback = 1;

// The position pack's entries for x, y and z (stored x, z, y).
constexpr uint32_t kPosX = 0;
constexpr uint32_t kPosY = 2;
constexpr uint32_t kPosZ = 1;

}  // namespace

// _avatarNetSyncDOV1CreatePack(inst, buffer, offset): the version 1 create message at *offset, advanced past it.
void _avatarNetSyncDOV1CreatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = AsAvatar(inst);
  netPackInst_s* pack = &avatarNetSyncGetWorkspace()->dov1CreatePack;
  uint32_t type = SceneTypeOf(avatar->scene);
  if (type >= kSceneTypes) {
    type = kSceneTypeFallback;
  }
  online::netPackInstCompressTo(pack, buffer, &type, 0, *offset);
  mlVec position;
  avatarPosGet(avatar, &position);
  const uint32_t at = EntryIndexInBits(pack, kEntryPosition) + *offset;
  online::netPackInst_s* posPack = online::mlNetPosGetPack();
  online::netPackInstCompressTo(posPack, buffer, &position.x, kPosX, at);
  online::netPackInstCompressTo(posPack, buffer, &position.y, kPosY, at);
  online::netPackInstCompressTo(posPack, buffer, &position.z, kPosZ, at);
  // The original reads the rotation into the position's frame slot.
  mlRot_s rotation;
  avatarRotGetPYR(avatar, &rotation);
  ml::mlNetRotCompressTo(buffer, &rotation, EntryIndexInBits(pack, kEntryRotation) + *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_821EA928, _avatarNetSyncDOV1CreatePack);

// _avatarNetSyncDOV1CreateUnpack(inst, params, buffer, offset): the version 1 create message read into its params.
void _avatarNetSyncDOV1CreateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  avatarNetSyncDOV1CreateParams_s* create = reinterpret_cast<avatarNetSyncDOV1CreateParams_s*>(params);
  netPackInst_s* pack = &avatarNetSyncGetWorkspace()->dov1CreatePack;
  uint32_t type = 0;
  online::netPackInstCompressFrom(pack, buffer, &type, 0, *offset);
  create->sceneType = type;
  const uint32_t at = EntryIndexInBits(pack, kEntryPosition) + *offset;
  online::netPackInst_s* posPack = online::mlNetPosGetPack();
  online::netPackInstCompressFrom(posPack, buffer, &create->position.x, kPosX, at);
  online::netPackInstCompressFrom(posPack, buffer, &create->position.y, kPosY, at);
  online::netPackInstCompressFrom(posPack, buffer, &create->position.z, kPosZ, at);
  ml::mlNetRotCompressFrom(buffer, &create->rotation, EntryIndexInBits(pack, kEntryRotation) + *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_821EAA58, _avatarNetSyncDOV1CreateUnpack);

// _avatarNetSyncDOV1CreateGetInitialSizeInBits(inst): the bits of the version 1 create message.
uint32_t _avatarNetSyncDOV1CreateGetInitialSizeInBits(const obj::objInst_s* inst) {
  return avatarNetSyncGetWorkspace()->dov1CreatePack.sizeInBits;
}
DETIP_NATIVE(sub_821EAB30, _avatarNetSyncDOV1CreateGetInitialSizeInBits);

}  // namespace detip::native::avatar
