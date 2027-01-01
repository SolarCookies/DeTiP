// entity_avatar_pinata_flowerhead_netsync, native: the flower head's net sync: its create message (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_netsync.cpp).
// The linker put the home's version 1 params size here too.

#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_net_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

constexpr uint32_t kLitFrames = 6;                                // a lit head fires off its particles this many frames
constexpr float kFadeStart = std::bit_cast<float>(0x4CBEBC20u);  // 0x82161A0C: 1e8

entityAvatarPinataFlowerHeadCreateParams_s* HeadParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataFlowerHeadCreateParams_s*>(params);
}

// A flag written through the one bit pack, and the offset moved past it.
void PackFlag(uint8_t* buffer, uint32_t flag, uint32_t* offset) {
  netPackInst_s* pack = platform::online::netPackGetFlagPack();
  platform::online::netPackInstCompressTo(pack, buffer, &flag, 0, *offset);
  *offset += produce_net::EntryBits(pack, 0);
}

}  // namespace

// _entityAvatarPinataFlowerHeadNetSyncGetCreateSize(inst): the bits of the flower head's create message: its value
// pack three times and two flag bits, and its spin pack when it spins.
uint32_t _entityAvatarPinataFlowerHeadNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t entry = produce_net::PackBits(platform::online::netPackPinataGetFlowerHeadValuePack());
  const uint32_t size = entry + ((entry << 1) & 0xFFFFFFFEu) + 2u;
  const auto* head = avatar_support::EntityPartOf<entityAvatarPinataFlowerHeadInst_s>(avatar_support::AsAvatar(inst));
  if (head->colourDisp.get() == nullptr) {
    return size;
  }
  return produce_net::PackBits(platform::online::netPackPinataGetFlowerHeadSpinPack()) + size;
}
DETIP_NATIVE(sub_8233D870, _entityAvatarPinataFlowerHeadNetSyncGetCreateSize);

// _entityAvatarPinataFlowerHeadNetSyncGetCreateParamsSize(params): the create params' size (332 bytes on the guest; the
// bud's version 1 create shares it).
uint32_t _entityAvatarPinataFlowerHeadNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataFlowerHeadCreateParams_s));
}
DETIP_NATIVE(sub_8233D8A0, _entityAvatarPinataFlowerHeadNetSyncGetCreateParamsSize);

// _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize(params): the size of the home's version 1 create params (344
// bytes on the guest), the native home's struct.
uint32_t _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataHomeDOV1CreateParams_s));
}
DETIP_NATIVE(sub_823448B0, _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize);

// _entityAvatarPinataFlowerHeadNetSyncPackCreate(head, buffer, offset): its mode, wanted mode and mode before, whether
// it spins and its colour displacement's two reasons when it does, and whether it is lit.
void _entityAvatarPinataFlowerHeadNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataFlowerHeadInst_s* head = FlowerHeadOf(avatar_support::AsAvatar(inst));
  netPackInst_s* values = platform::online::netPackPinataGetFlowerHeadValuePack();
  for (const int32_t* field : {&head->mode, &head->wantedMode, &head->prevMode}) {
    platform::online::netPackInstCompressTo(values, buffer, field, 0, *offset);
    *offset += produce_net::PackBits(values);
  }
  bif::bifColourDisp_s* spin = head->colourDisp;
  PackFlag(buffer, spin != nullptr ? 1u : 0u, offset);
  if (spin != nullptr) {
    netPackInst_s* spinPack = platform::online::netPackPinataGetFlowerHeadSpinPack();
    platform::online::netPackInstCompressTo(spinPack, buffer, &head->colourDisp->originReason, 0, *offset);
    platform::online::netPackInstCompressTo(spinPack, buffer, &head->colourDisp->targetReason, 1, *offset);
    *offset += produce_net::PackBits(spinPack);
  }
  PackFlag(buffer, head->fireOffParticleEffect != 0 ? 1u : 0u, offset);
}
DETIP_NATIVE(sub_8233D8A8, _entityAvatarPinataFlowerHeadNetSyncPackCreate);

// _entityAvatarPinataFlowerHeadNetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataFlowerHeadNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataFlowerHeadCreateParams_s* create = HeadParams(params);
  netPackInst_s* values = platform::online::netPackPinataGetFlowerHeadValuePack();
  for (int32_t* field : {&create->mode, &create->wantedMode, &create->prevMode}) {
    platform::online::netPackInstCompressFrom(values, buffer, field, 0, *offset);
    *offset += produce_net::PackBits(values);
  }
  *offset += net::netPackPinataCompressBoolFrom(buffer, &create->spins, *offset);
  if (create->spins != 0) {
    netPackInst_s* spinPack = platform::online::netPackPinataGetFlowerHeadSpinPack();
    platform::online::netPackInstCompressFrom(spinPack, buffer, &create->originReason, 0, *offset);
    platform::online::netPackInstCompressFrom(spinPack, buffer, &create->targetReason, 1, *offset);
    *offset += produce_net::PackBits(spinPack);
  }
  uint32_t lit = 0;
  *offset += net::netPackPinataCompressBoolFrom(buffer, &lit, *offset);
  create->lit = lit;
}
DETIP_NATIVE(sub_8233DA30, _entityAvatarPinataFlowerHeadNetSyncUnpackCreate);

// _entityAvatarPinataFlowerHeadNetSyncCreateExecute(obj, params): modes 4 and 8 hand the create to the scene record of
// the box the params name (and return null); otherwise the pinata avatar is made, given a food source in the scene of
// the params' scene state, its modes, its fade restarted, its colour displacement made when it spins, and lit when it
// was. Returns it, or null.
obj::objInst_s* _entityAvatarPinataFlowerHeadNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataFlowerHeadCreateParams_s* create = HeadParams(params);
  const int32_t mode = create->mode;
  if (mode == kFlowerHeadModeExploded || mode == kFlowerHeadModeHarvested) {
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
  avatarInst_s* head = avatar_support::AsAvatar(made);
  entityAvatarPinataFlowerHeadInst_s* part = FlowerHeadOf(head);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kFlowerHeadParamsSceneState, sizeof(sceneState));
  entityAvatarPinataFlowerHeadCreateFoodSource(head, app::appSceneGetSceneInState(sceneState));
  entityAvatarPinataFlowerHeadSetMode(head, create->mode);
  part->wantedMode = create->wantedMode;
  part->timer = kFadeStart;
  part->prevMode = create->prevMode;
  if (create->spins != 0) {
    part->colourDisp = bif::bifColourDispCreate(head, FlowerHeadStats(head)->colourDisp, create->originReason, create->targetReason);
  }
  part->fireOffParticleEffect = create->lit != 0 ? kLitFrames : 0u;
  return made;
}
DETIP_NATIVE(sub_8233DB50, _entityAvatarPinataFlowerHeadNetSyncCreateExecute);

}  // namespace detip::native::entity
