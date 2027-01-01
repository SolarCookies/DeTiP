// avatar_netsync_update, native: an avatar's update message: whether it is still, then by its net sync update type its
// position, rotation or both, and taking a received position when it moved far enough.

#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/avatar/avatar_support.h"
#include "ml/ml_rot.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

using namespace netsync;
namespace online = platform::online;
namespace {

constexpr uint32_t kPositionBits = 43;

// The distance a received position must be from the avatar's to be taken (flt_82BF563C, a variable of the original,
// 1 by default).
float newPosThreshold = 1.0f;

// A vector cleared in the order of the original's stores.
void ClearVec(mlVec* vec) {
  *vec = {};
}

}  // namespace

// avatar_meAvatarNetSyncUpdatePackGeneralDetails(inst, buffer, bitOffset): an avatar that sends updates packs whether
// it is still, then by its update type its position, its rotation (whole, or its yaw alone) or both.
void avatar_meAvatarNetSyncUpdatePackGeneralDetails(avatarInst_s* inst, uint8_t* buffer, uint32_t* bitOffset) {
  if (inst->_netsync.type == kNetSyncUpdateNone) {
    return;
  }
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  const uint32_t still = inst->_netsync.still != 0 ? 1u : 0u;
  online::netPackInstCompressTo(&workspace->updateStillPack, buffer, &still, 0, *bitOffset);
  *bitOffset += workspace->updateStillPack.sizeInBits;
  const app::appScene_s* scene = inst->scene;
  // The original's two frame slots: the position at +88 and the rotation at +104, swapped for a position and yaw.
  mlVec position;
  mlRot_s rotation;
  switch (inst->_netsync.type) {
    case kNetSyncUpdatePos:
      // The position is written at its pack's first entry.
      avatarPosGet(inst, &position);
      ml::mlNetPosCompressTo(buffer, &position, EntryIndexInBits(&workspace->updatePositionPack, 0) + *bitOffset, inst->scene, 0);
      *bitOffset += workspace->updatePositionPack.sizeInBits;
      break;
    case kNetSyncUpdatePosAndRot:
      avatarPosGet(inst, &position);
      avatarRotGetPYR(inst, &rotation);
      *bitOffset += ml::mlNetPosCompressTo(buffer, &position, *bitOffset, scene, 0);
      *bitOffset += ml::mlNetRotCompressTo(buffer, &rotation, *bitOffset);
      break;
    case kNetSyncUpdateRot:
      avatarRotGetPYR(inst, &rotation);
      *bitOffset += ml::mlNetRotCompressTo(buffer, &rotation, *bitOffset);
      break;
    case kNetSyncUpdateYaw:
      avatarRotGetPYR(inst, &rotation);
      online::netPackInstCompressTo(&workspace->updateYawPack, buffer, &rotation.y, 0, *bitOffset);
      *bitOffset += workspace->updateYawPack.sizeInBits;
      break;
    case kNetSyncUpdatePosAndYaw:
      avatarPosGet(inst, &position);
      avatarRotGetPYR(inst, &rotation);
      ml::mlRotWrap(&rotation);
      *bitOffset += ml::mlNetPosCompressTo(buffer, &position, *bitOffset, scene, 0);
      *bitOffset += ml::mlNetRotCompressYawTo(buffer, rotation.y, *bitOffset);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_821EAE58, avatar_meAvatarNetSyncUpdatePackGeneralDetails);

// avatar_meAvatarNetSyncUpdateUnpackGeneralDetails(inst, buffer, bitOffset): the update read back: past the still
// flag, the position (taken when far enough from the avatar's) and the rotation its update type sends.
void avatar_meAvatarNetSyncUpdateUnpackGeneralDetails(avatarInst_s* inst, const uint8_t* buffer, uint32_t* bitOffset) {
  if (inst->_netsync.type == kNetSyncUpdateNone) {
    return;
  }
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  *bitOffset += workspace->updateStillPack.sizeInBits;
  mlVec position;
  mlRot_s rotation;
  switch (inst->_netsync.type) {
    case kNetSyncUpdatePos: {
      const uint32_t offset = EntryIndexInBits(&workspace->updatePositionPack, 0) + *bitOffset;
      ClearVec(&position);
      ml::mlNetPosCompressFrom(buffer, &position, offset, inst->scene, 0);
      *bitOffset += workspace->updatePositionPack.sizeInBits;
      meAvatarNetSyncUpdateTestAndSetNewPos(inst, &position);
      break;
    }
    case kNetSyncUpdatePosAndRot:
      ClearVec(&position);
      rotation = {};
      *bitOffset += ml::mlNetPosCompressFrom(buffer, &position, *bitOffset, inst->scene, 0);
      *bitOffset += ml::mlNetRotCompressFrom(buffer, &rotation, *bitOffset);
      meAvatarNetSyncUpdateTestAndSetNewPos(inst, &position);
      avatarRotSetPYR(inst, &rotation);
      break;
    case kNetSyncUpdateRot:
      rotation.p = 0.0f;
      rotation.r = 0.0f;
      rotation.y = 0.0f;
      *bitOffset += ml::mlNetRotCompressFrom(buffer, &rotation, *bitOffset);
      avatarRotSetPYR(inst, &rotation);
      break;
    case kNetSyncUpdateYaw:
      rotation.r = 0.0f;
      rotation.y = 0.0f;
      rotation.p = 0.0f;
      online::netPackInstCompressFrom(&workspace->updateYawPack, buffer, &rotation.y, 0, *bitOffset);
      *bitOffset += workspace->updateYawPack.sizeInBits;
      avatarRotSetPYR(inst, &rotation);
      break;
    case kNetSyncUpdatePosAndYaw:
      // Here the yaw comes through the maths library's yaw pack, not the update's.
      ClearVec(&position);
      *bitOffset += ml::mlNetPosCompressFrom(buffer, &position, *bitOffset, inst->scene, 0);
      rotation.r = 0.0f;
      rotation.y = 0.0f;
      rotation.p = 0.0f;
      online::netPackInstCompressFrom(online::mlNetRotGetYawPack(), buffer, &rotation.y, 0, *bitOffset);
      *bitOffset += online::mlNetRotGetYawPack()->sizeInBits;
      meAvatarNetSyncUpdateTestAndSetNewPos(inst, &position);
      avatarRotSetPYR(inst, &rotation);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_821EB068, avatar_meAvatarNetSyncUpdateUnpackGeneralDetails);

// avatarNetSyncUpdateInitDataTable(): the update pack instances set up over their entries: the still flag, a position,
// three entries and a yaw.
void avatarNetSyncUpdateInitDataTable() {
  avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  InitPack(&workspace->updateStillPack, online::netPackGetAvatarEntries(online::netPackAvatarEntries::kUpdateStill), 1);
  InitPack(&workspace->updatePositionPack, online::netPackGetAvatarEntries(online::netPackAvatarEntries::kUpdatePosition), 1);
  InitPack(&workspace->updatePositionsPack, online::netPackGetAvatarEntries(online::netPackAvatarEntries::kUpdatePositions), 3);
  InitPack(&workspace->updateYawPack, online::netPackGetAvatarEntries(online::netPackAvatarEntries::kUpdateYaw), 1);
}
DETIP_NATIVE(sub_821EAC20, avatarNetSyncUpdateInitDataTable);

// _avatarNetSyncUpdatePack(inst, buffer, offset): avatar_meAvatarNetSyncUpdatePackGeneralDetails.
void _avatarNetSyncUpdatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar_meAvatarNetSyncUpdatePackGeneralDetails(AsAvatar(inst), buffer, offset);
}
DETIP_NATIVE(sub_821EAD18, _avatarNetSyncUpdatePack);

// _avatarNetSyncUpdateUnpack(inst, params, buffer, offset): avatar_meAvatarNetSyncUpdateUnpackGeneralDetails, which
// takes no params.
void _avatarNetSyncUpdateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  avatar_meAvatarNetSyncUpdateUnpackGeneralDetails(AsAvatar(inst), buffer, offset);
}
DETIP_NATIVE(sub_821EAD20, _avatarNetSyncUpdateUnpack);

// _avatarNetSyncUpdateGetInitialSizeInBits(inst): the bits of the update message: the still flag and what the update
// type sends; 0 for an avatar that sends no updates.
uint32_t _avatarNetSyncUpdateGetInitialSizeInBits(const obj::objInst_s* inst) {
  const uint32_t type = reinterpret_cast<const avatarInst_s*>(inst)->_netsync.type;
  if (type == kNetSyncUpdateNone) {
    return 0;
  }
  const avatarNetSyncWorkspace_s* workspace = avatarNetSyncGetWorkspace();
  const uint32_t still = workspace->updateStillPack.sizeInBits;
  switch (type) {
    case kNetSyncUpdatePos:
      return workspace->updatePositionPack.sizeInBits + still;
    case kNetSyncUpdatePosAndRot:
      return online::mlNetRotGetPack()->sizeInBits + still + kPositionBits;
    case kNetSyncUpdateRot:
      return online::mlNetRotGetPack()->sizeInBits + still;
    case kNetSyncUpdateYaw:
      return workspace->updateYawPack.sizeInBits + still;
    case kNetSyncUpdatePosAndYaw:
      return online::mlNetRotGetYawPack()->sizeInBits + still + kPositionBits;
    default:
      return still;
  }
}
DETIP_NATIVE(sub_821EAD30, _avatarNetSyncUpdateGetInitialSizeInBits);

// meAvatarNetSyncUpdateTestAndSetNewPos(inst, pos): a received position taken when it is farther than the threshold
// from the avatar's.
void meAvatarNetSyncUpdateTestAndSetNewPos(avatarInst_s* inst, const mlVec* pos) {
  mlVec current;
  avatarPosGet(inst, &current);
  const float threshold = newPosThreshold;
  const float distance = std::fabs(Distance(*pos, current));
  if (distance > threshold) {
    avatarPosSet(inst, pos);
  }
}
DETIP_NATIVE(sub_821EADE0, meAvatarNetSyncUpdateTestAndSetNewPos);

}  // namespace detip::native::avatar
