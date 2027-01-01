// entity_avatar_pinata_fence_dov2netsync, native: the fence as a digital object, version 2 of its create message (the
// pinata avatar's).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_net.h"

namespace detip::native::entity {

namespace {

// The version 2 create params: the pinata avatar's part (the guest's unpacked bytes: 200) and a word after it.
constexpr uint32_t kPinataAvatarDOV2ParamsSize = 200;

struct fenceDOV2CreateParams_s {
  uint8_t pinataavatar[kPinataAvatarDOV2ParamsSize];  // +0x00
  uint32_t unknown_C8;                                // +0xC8
};

static_assert(sizeof(fenceDOV2CreateParams_s) == 204);

}  // namespace

// _entityAvatarPinataFenceDOV2NetSyncGetCreateParamsSize(params): the create params' size (204 bytes on the guest).
uint32_t _entityAvatarPinataFenceDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(fenceDOV2CreateParams_s));
}
DETIP_NATIVE(sub_823388B0, _entityAvatarPinataFenceDOV2NetSyncGetCreateParamsSize);

namespace fence {

// j_pinataavatarDOV2NetSyncCreateExecute(obj, params): the jump to the pinata avatar's version 2 create execute.
obj::objInst_s* j_pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
}
DETIP_NATIVE(sub_823388B8, j_pinataavatarDOV2NetSyncCreateExecute);

}  // namespace fence

}  // namespace detip::native::entity
