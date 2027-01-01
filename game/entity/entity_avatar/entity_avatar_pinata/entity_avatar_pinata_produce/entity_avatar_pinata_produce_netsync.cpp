// entity_avatar_pinata_produce_netsync, native: a produce over the network: its create message (mode and owner flag),
// its creation (in the scene of the params' state; modes 5 and 6 go to the scene record the params name instead) and
// its mode changes (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_netsync.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_net_pending.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

constexpr uint32_t kLiveMode = 214;
constexpr uint32_t kAbilityEat = 10;
constexpr uint32_t kJuiceNotEatable = 0x20 | 0x40 | 0x80;  // the juice's props that switch ability 10 off

entityAvatarPinataProduceCreateParams_s* ProduceParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataProduceCreateParams_s*>(params);
}

}  // namespace

// _entityAvatarPinataProduceNetSyncGetCreateSize(produce): the bits of the create pack.
uint32_t _entityAvatarPinataProduceNetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return produce_net::PackBits(platform::online::netPackPinataGetProducePack());
}
DETIP_NATIVE(sub_823522D8, _entityAvatarPinataProduceNetSyncGetCreateSize);

// _entityAvatarPinataProduceNetSyncPackCreate(produce, buffer, offset): the mode and owner flag entries of the pack.
void _entityAvatarPinataProduceNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataProduceInst_s* produce = ProduceOf(avatar_support::AsAvatar(inst));
  netPackInst_s* pack = platform::online::netPackPinataGetProducePack();
  platform::online::netPackInstCompressTo(pack, buffer, &produce->mode, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &produce->prevMode, 1, *offset);
  *offset += produce_net::PackBits(pack);
}
DETIP_NATIVE(sub_823522E8, _entityAvatarPinataProduceNetSyncPackCreate);

// _entityAvatarPinataProduceNetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params.
void _entityAvatarPinataProduceNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataProduceCreateParams_s* create = ProduceParams(params);
  netPackInst_s* pack = platform::online::netPackPinataGetProducePack();
  platform::online::netPackInstCompressFrom(pack, buffer, &create->mode, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->prevMode, 1, *offset);
  *offset += produce_net::PackBits(pack);
}
DETIP_NATIVE(sub_82352350, _entityAvatarPinataProduceNetSyncUnpackCreate);

// _entityAvatarPinataProduceNetSyncCreateExecute(obj, params): mode 8 comes back as 2; modes 5 and 6 hand the create to
// the scene record of the box the params name (and return null); otherwise the pinata avatar is made, made a food
// source of the garden of the scene in the params' state, put in its mode (mode 1 is kept for when it is put in a
// scene) with its owner flag, and its eat ability switched off when its juice says so. Returns it, or null.
obj::objInst_s* _entityAvatarPinataProduceNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataProduceCreateParams_s* create = ProduceParams(params);
  if (create->mode == kProduceModeSquashed) {
    create->mode = kProduceModeResting;
  }
  const int32_t mode = create->mode;
  if (mode == kProduceModeBeingEaten || mode == kProduceModeBeingHarvested) {
    avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(params->gameId.key);
    if (record != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(record, params);
    }
    return nullptr;
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* produce = avatar_support::AsAvatar(made);
  entityAvatarPinataProduceInst_s* part = ProduceOf(produce);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kProduceParamsSceneState, sizeof(sceneState));
  entityAvatarPinataProduceInsertFoodSource(produce, app::appSceneGetSceneInState(sceneState));
  const int32_t start = create->mode;
  if (start == kProduceModeHidden) {
    part->wantedMode = kProduceModeHidden;
  } else {
    entityAvatarPinataProduceSetMode(produce, start);
  }
  part->prevMode = create->prevMode;
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(produce->_teamData.get());
  if ((juice->props & kJuiceNotEatable) != 0) {
    support::supportPinataMsg_Send_AbilityModify(produce, kAbilityEat, 0);
  }
  return made;
}
DETIP_NATIVE(sub_823523B8, _entityAvatarPinataProduceNetSyncCreateExecute);

// entityAvatarPinataProduceNetSyncSendMode(produce, mode): every session member told the produce's new mode (live
// message 214: the game id, then the mode through the create pack's first entry).
void entityAvatarPinataProduceNetSyncSendMode(avatarInst_s* produce, int32_t mode) {
  netPackInst_s* pack = platform::online::netPackPinataGetProducePack();
  uint8_t* buffer = produce_net::GetDataBuffer(1u);
  produce_net::PackGameId(buffer, produce);
  platform::online::netPackInstCompressTo(pack, buffer, &mode, 0, produce_net::kGameIdBits);
  produce_net::SendToSessionMembers(kLiveMode, buffer, produce_net::EntryBits(pack, 0) + produce_net::kGameIdBits);
  produce_net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82352508, entityAvatarPinataProduceNetSyncSendMode);

}  // namespace detip::native::entity
