// avatar_netsync_dov2create, native: an avatar's version 2 create message: only its rotation.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"

namespace detip::native::avatar {

using namespace netsync;
namespace online = platform::online;

// _avatarNetSyncDOV2CreatePack(inst, buffer, offset): the avatar's world rotation at *offset, advanced past it.
void _avatarNetSyncDOV2CreatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  netPackInst_s* pack = &avatarNetSyncGetWorkspace()->dov2CreatePack;
  mlRot_s rotation;
  avatarRotGetPYR(AsAvatar(inst), &rotation);
  ml::mlNetRotCompressTo(buffer, &rotation, EntryIndexInBits(pack, 0) + *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_821EAB48, _avatarNetSyncDOV2CreatePack);

// _avatarNetSyncDOV2CreateUnpack(inst, params, buffer, offset): the rotation read into the params.
void _avatarNetSyncDOV2CreateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  netPackInst_s* pack = &avatarNetSyncGetWorkspace()->dov2CreatePack;
  ml::mlNetRotCompressFrom(buffer, &reinterpret_cast<avatarNetSyncDOV2CreateParams_s*>(params)->rotation, EntryIndexInBits(pack, 0) + *offset);
  *offset += pack->sizeInBits;
}
DETIP_NATIVE(sub_821EABA0, _avatarNetSyncDOV2CreateUnpack);

// _avatarNetSyncDOV2CreateGetInitialSizeInBits(inst): the bits of the version 2 create message.
uint32_t _avatarNetSyncDOV2CreateGetInitialSizeInBits(const obj::objInst_s* inst) {
  return avatarNetSyncGetWorkspace()->dov2CreatePack.sizeInBits;
}
DETIP_NATIVE(sub_821EAC08, _avatarNetSyncDOV2CreateGetInitialSizeInBits);

// _avatarNetSyncDOV2CreateGetParamsSize(params): the bytes of the version 2 create params (36 on the guest).
uint32_t _avatarNetSyncDOV2CreateGetParamsSize(const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(avatarNetSyncDOV2CreateParams_s));
}
DETIP_NATIVE(sub_821EAC18, _avatarNetSyncDOV2CreateGetParamsSize);

}  // namespace detip::native::avatar
