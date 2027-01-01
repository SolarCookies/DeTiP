// entity_avatar_pinata_bud_donetsync, native: the bud as a digital object, version 1 of its create message (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_donetsync.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_net.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kVersion1 = 1;

// The version 1 packs: the modes, the values and the game id pack the parent's uid goes through.
bud_net::CreatePacks Packs() {
  return {platform::online::netPackPinataGetBudModesPack(kVersion1), platform::online::netPackPinataGetBudValuesPack(kVersion1), platform::online::netPackPinataGetGameIdPack()};
}

entityAvatarPinataBudDOV1CreateParams_s* BudParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataBudDOV1CreateParams_s*>(params);
}

}  // namespace

// entityAvatarPinataBudDOV1NetSyncGetCreateSize(bud): the bits of the bud's create message: its packs, two flag bits,
// and for a bud whose net sync is new on a parent the parent's uid and game id.
uint32_t entityAvatarPinataBudDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  return bud_net::CreateBits(Packs(), bud_net::SendsParent(avatar_support::AsAvatar(inst)));
}
DETIP_NATIVE(sub_8231BFD0, entityAvatarPinataBudDOV1NetSyncGetCreateSize);

// entityAvatarPinataBudDOV1NetSyncPackCreate(bud, buffer, offset): the bud's part of its version 1 create message; a
// new bud on a parent sends the parent, and the food source goes as two flags.
void entityAvatarPinataBudDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* bud = avatar_support::AsAvatar(inst);
  bud_net::PackCreate(Packs(), bud, buffer, offset, bud_net::SendsParent(bud), [&](uint32_t has, uint32_t enabled) {
    *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, has, *offset);
    *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, enabled, *offset);
  });
}
DETIP_NATIVE(sub_8231C020, entityAvatarPinataBudDOV1NetSyncPackCreate);

// entityAvatarPinataBudDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the bud's part read into the params.
void entityAvatarPinataBudDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  bud_net::UnpackCreate(Packs(), &BudParams(params)->bud, buffer, offset, net::netPackDOV1PinataCompressBoolFrom);
}
DETIP_NATIVE(sub_8231C2C8, entityAvatarPinataBudDOV1NetSyncUnpackCreate);

// entityAvatarPinataBudDOV1NetSyncCreateExecute(obj, params): the bud made from its version 1 create params, its food
// source in the app scene of the params' state (+24 of version 1's). Returns the bud, or null.
obj::objInst_s* entityAvatarPinataBudDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataBudDOV1CreateParams_s* create = BudParams(params);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kBudDOV1ParamsSceneState, sizeof(sceneState));
  return bud_net::CreateExecute(inst, params, &create->bud, pinataavatar::_pinataavatarDOV1NetSyncCreateExecute, app::appSceneGetSceneInState(sceneState));
}
DETIP_NATIVE(sub_8231C4B8, entityAvatarPinataBudDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
