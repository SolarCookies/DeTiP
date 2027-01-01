// avatar_netsync_create, native: an avatar's create message: the app scene type of its scene, whether its position is
// sent in full, its position and its rotation.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"

namespace detip::native::avatar {

using namespace netsync;
namespace online = platform::online;

namespace {

// The bits of a position, short or in full.
constexpr uint32_t kPositionBits = 43;
constexpr uint32_t kPositionBitsFull = 77;

}  // namespace

// _avatarNetSyncCreatePack(inst, buffer, offset): the create message written at *offset, which is advanced past it.
void _avatarNetSyncCreatePack(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = AsAvatar(inst);
  const uint32_t full = (avatar->objectInstance._netsync.properties >> 9) & 1u;
  uint32_t value = SceneTypeOf(avatar->scene);
  online::netPackInst_s* scenePack = online::netPackGetCreateScenePack();
  online::netPackInstCompressTo(scenePack, buffer, &value, 0, *offset);
  *offset += FirstEntryBits(scenePack);
  value = full != 0 ? 1u : 0u;
  online::netPackInst_s* flagPack = online::netPackGetFlagPack();
  online::netPackInstCompressTo(flagPack, buffer, &value, 0, *offset);
  *offset += FirstEntryBits(flagPack);
  mlVec position;
  avatarPosGet(avatar, &position);
  const uint32_t positionBits = ml::mlNetPosCompressTo(buffer, &position, *offset, avatar->scene, static_cast<int32_t>(full));
  *offset += positionBits;
  // The original reads the rotation into the same frame slot as the position.
  mlRot_s rotation;
  avatarRotGetPYR(avatar, &rotation);
  const uint32_t rotationBits = ml::mlNetRotCompressTo(buffer, &rotation, *offset);
  *offset += rotationBits;
}
DETIP_NATIVE(sub_821EA568, _avatarNetSyncCreatePack);

// _avatarNetSyncCreateUnpack(inst, params, buffer, offset): the create message read at *offset into the create params;
// the position is placed in the scene of the type it names.
void _avatarNetSyncCreateUnpack(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  avatarNetSyncCreateParams_s* create = reinterpret_cast<avatarNetSyncCreateParams_s*>(params);
  uint32_t sceneType = 0;
  online::netPackInst_s* scenePack = online::netPackGetCreateScenePack();
  online::netPackInstCompressFrom(scenePack, buffer, &sceneType, 0, *offset);
  *offset += FirstEntryBits(scenePack);
  create->sceneType = sceneType;
  uint32_t full = 0;
  const uint32_t flagBits = net::netPackPinataCompressBoolFrom(buffer, &full, *offset);
  *offset += flagBits;
  app::appScene_s* scene = appSceneGetSceneInState(create->sceneType);
  const uint32_t positionBits = ml::mlNetPosCompressFrom(buffer, &create->position, *offset, scene, static_cast<int32_t>(full));
  *offset += positionBits;
  const uint32_t rotationBits = ml::mlNetRotCompressFrom(buffer, &create->rotation, *offset);
  *offset += rotationBits;
}
DETIP_NATIVE(sub_821EA6A0, _avatarNetSyncCreateUnpack);

// _avatarNetSyncCreateGetInitialSizeInBits(inst): the bits of the create message: the rotation, the position (in full
// for an avatar whose position is sent in full), the scene type and the flag.
uint32_t _avatarNetSyncCreateGetInitialSizeInBits(const obj::objInst_s* inst) {
  const uint32_t full = inst->_netsync.properties & kNetSyncFullPosition;
  const uint32_t positionBits = full != 0 ? kPositionBitsFull : kPositionBits;
  return online::mlNetRotGetPack()->sizeInBits + positionBits + FirstEntryBits(online::netPackGetCreateScenePack()) + 1;
}
DETIP_NATIVE(sub_821EA788, _avatarNetSyncCreateGetInitialSizeInBits);

}  // namespace detip::native::avatar
