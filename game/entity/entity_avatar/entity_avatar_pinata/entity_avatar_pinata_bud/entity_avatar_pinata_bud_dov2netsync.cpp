// entity_avatar_pinata_bud_dov2netsync, native: the bud as a digital object, version 2 of its create message (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_dov2netsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_net.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kVersion2 = 2;
constexpr int32_t kAppSceneGarden = 1;  // the app scene state of the garden

// The version 2 packs: the modes, the values and the pinata pack workspace's uid pack.
bud_net::CreatePacks Packs() {
  return {platform::online::netPackPinataGetBudModesPack(kVersion2), platform::online::netPackPinataGetBudValuesPack(kVersion2), platform::online::netPackPinataGetPack(bud_net::kPackUid)};
}

entityAvatarPinataBudDOV2CreateParams_s* BudParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataBudDOV2CreateParams_s*>(params);
}

}  // namespace

// entityAvatarPinataBudDOV2NetSyncGetCreateSize(bud): the bits of the bud's create message: its packs, two flag bits,
// and for a bud whose net sync is new on a parent the part's uid and game id.
uint32_t entityAvatarPinataBudDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  return bud_net::CreateBits(Packs(), bud_net::SendsParent(avatar_support::AsAvatar(inst)));
}
DETIP_NATIVE(sub_8231C630, entityAvatarPinataBudDOV2NetSyncGetCreateSize);

// entityAvatarPinataBudDOV2NetSyncPackCreate(bud, buffer, offset): the bud's part of its version 2 create message; a
// new bud on a parent sends the parent, and the food source goes through its own net sync.
void entityAvatarPinataBudDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* bud = avatar_support::AsAvatar(inst);
  bud_net::PackCreate(Packs(), bud, buffer, offset, bud_net::SendsParent(bud), [&](uint32_t has, uint32_t enabled) { scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled); });
}
DETIP_NATIVE(sub_8231C680, entityAvatarPinataBudDOV2NetSyncPackCreate);

// entityAvatarPinataBudDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the bud's part read into the params.
void entityAvatarPinataBudDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  bud_net::UnpackCreate(Packs(), &BudParams(params)->bud, buffer, offset, net::netPackPinataCompressBoolFrom);
}
DETIP_NATIVE(sub_8231C910, entityAvatarPinataBudDOV2NetSyncUnpackCreate);

// entityAvatarPinataBudDOV2NetSyncCreateExecute(obj, params): the bud made from its version 2 create params, its food
// source in the garden's app scene. Returns the bud, or null.
obj::objInst_s* entityAvatarPinataBudDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return bud_net::CreateExecute(inst, params, &BudParams(params)->bud, pinataavatar::_pinataavatarDOV2NetSyncCreateExecute, app::appSceneGetSceneInState(kAppSceneGarden));
}
DETIP_NATIVE(sub_8231CB00, entityAvatarPinataBudDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
