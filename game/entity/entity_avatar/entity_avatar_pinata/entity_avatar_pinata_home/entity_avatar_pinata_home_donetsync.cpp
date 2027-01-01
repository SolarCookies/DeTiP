// entity_avatar_pinata_home_donetsync, native: a pinata home as a digital object, version 1 of its create message: its
// mode, its desired mode and the game ids of the five animals that live in it.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_support.h"

namespace detip::native::entity {

using namespace home;

// _entityAvatarPinataHomeDOV1NetSyncGetCreateSize(inst): the mode and desired mode packs and the 105 bits every create
// message starts with. Retail quirk: the five game ids the pack writes are not counted.
uint32_t _entityAvatarPinataHomeDOV1NetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return (PackBits(platform::online::netPackPinataHomeGetDOV1Pack()) << 1) + kCreateHeaderBits;
}
DETIP_NATIVE(sub_82344898, _entityAvatarPinataHomeDOV1NetSyncGetCreateSize);

// _entityAvatarPinataHomeDOV1NetSyncPackCreate(inst, buffer, offset): the mode, the desired mode, then the game id of
// each resident (an empty id for a free bed).
void _entityAvatarPinataHomeDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* home = avatar_support::AsAvatar(inst);
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  const netPackInst_s* pack = platform::online::netPackPinataHomeGetDOV1Pack();
  PackAt(pack, buffer, &part->mode, offset);
  PackAt(pack, buffer, &part->desiredMode, offset);
  obj::gameIdComplete_s id{};
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    const avatarInst_s* resident = part->reservedBeds[i];
    if (resident != nullptr) {
      CopyGameId(&id, GameId(resident));
    } else {
      ClearGameId(&id);
    }
    PackId(buffer, &id, *offset);
    *offset += kGameIdBits;
  }
}
DETIP_NATIVE(sub_823448B8, _entityAvatarPinataHomeDOV1NetSyncPackCreate);

// _entityAvatarPinataHomeDOV1NetSyncUnpackCreate(inst, params, buffer, offset): the mode, the desired mode and the five
// resident ids read into the create params.
void _entityAvatarPinataHomeDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataHomeDOV1CreateParams_s*>(params);
  const netPackInst_s* pack = platform::online::netPackPinataHomeGetDOV1Pack();
  UnpackAt(pack, buffer, &create->mode, offset);
  UnpackAt(pack, buffer, &create->desiredMode, offset);
  obj::gameIdComplete_s id{};
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    UnpackId(buffer, &id, *offset);
    CopyGameId(&create->residentIds[i], &id);
    *offset += kGameIdBits;
  }
}
DETIP_NATIVE(sub_823449E0, _entityAvatarPinataHomeDOV1NetSyncUnpackCreate);

// _entityAvatarPinataHomeDOV1NetSyncCreateExecute(inst, params): the pinata avatar made from the params, given its
// desired mode and put in its mode. Returns it, or null. (The residents are not moved in.)
obj::objInst_s* _entityAvatarPinataHomeDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  const auto* create = reinterpret_cast<const entityAvatarPinataHomeDOV1CreateParams_s*>(params);
  avatarInst_s* home = avatar_support::AsAvatar(made);
  HomeOf(home)->desiredMode = create->desiredMode;
  entityAvatarPinataHomeSetMode(home, create->mode);
  return made;
}
DETIP_NATIVE(sub_82344AE0, _entityAvatarPinataHomeDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
