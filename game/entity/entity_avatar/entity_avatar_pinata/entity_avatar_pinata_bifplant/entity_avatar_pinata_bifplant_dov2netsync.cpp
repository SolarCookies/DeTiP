// entity_avatar_pinata_bifplant_dov2netsync, native: the plant as a digital object, version 2 of its create message:
// version 1's fields and five of the plant's cheat flag bits.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_net.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr uint32_t kVersion2 = 2;
constexpr int32_t kStageReady = 4;  // a plant of this maturity or more has its meter display closed

plant::CreateVersion Version() {
  return {entityAvatarPinataBifPlantGetDOV2Pack(), net::netSyncDOV2BifPack, net::netSyncDOV2BifUnpack, platform::online::netPackPinataGetLevelPack(kVersion2), bif::bifLifespanDOV2NetSyncCompressTo, bif::bifLifespanDOV2NetSyncCompressFrom};
}

// The top five cheat flag bits as the sent value, through the original's bit field shifts.
uint32_t PackFlags(uint32_t flags) {
  const uint32_t a = (std::rotl(flags, 30) & 0x3FFFFFFFu) | (flags & 0xC0000000u);
  const uint32_t bit3 = flags & 0x10000000u;
  const uint32_t b = (std::rotl(a, 30) & 0x1FFFFFFFu) | (flags & 0xE0000000u);
  const uint32_t bit4 = flags & 0x08000000u;
  const uint32_t c = std::rotl(b, 30) & 0x0FFFFFFFu;
  const uint32_t d = std::rotl(c | bit3, 30) & 0x3FFFFFFFu;
  return std::rotl(d | bit4, 9) & 0x1FFu;
}

}  // namespace

// _entityAvatarPinataBifPlantDOV2NetSyncPackCreate(inst, buffer, offset): the plant's part of the create message.
void _entityAvatarPinataBifPlantDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(avatar);
  plant::PackCreate(Version(), avatar, part, buffer, offset, [part](auto& to, uint32_t& scratch) {
    scratch = PackFlags(part->cheatFlags);
    to(&scratch, 13);
  });
}
DETIP_NATIVE(sub_82308728, _entityAvatarPinataBifPlantDOV2NetSyncPackCreate);

// _entityAvatarPinataBifPlantDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the plant's part read into params.
void _entityAvatarPinataBifPlantDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<plant::plantDOV2CreateParams_s*>(params);
  plant::UnpackCreate(Version(), inst, &create->bifBits, &create->part, &create->bif, buffer, offset, [create](auto& from) { from(&create->flags, 13); });
}
DETIP_NATIVE(sub_82308950, _entityAvatarPinataBifPlantDOV2NetSyncUnpackCreate);

// _entityAvatarPinataBifPlantDOV2NetSyncExecuteCreate(obj, params): the pinata avatar made, then (in the top garden
// scene) the plant's fields and cheat flags, water level, lifespan, sway and bif parts applied; a grown plant's meter
// display is closed. Returns the plant, or null.
obj::objInst_s* _entityAvatarPinataBifPlantDOV2NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<plant::plantDOV2CreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(avatar);
  entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar);
  uint32_t flags = part->cheatFlags;
  plant::ExecuteFields(part, &create->part);
  // The sent bits 0 to 4 become cheat flag bits 31 down to 27, one at a time.
  for (uint32_t bit = 0; bit < 5; ++bit) {
    const uint32_t mask = 0x80000000u >> bit;
    flags = (std::rotl(create->flags, static_cast<int>(31 - bit * 2)) & mask) | (flags & ~mask);
    part->cheatFlags = flags;
  }
  if (create->part.maturity >= kStageReady) {
    JuiceOf(avatar)->display.showMeter = 0;
  }
  plant::ExecuteLevelAndLifespan(part, &create->part);
  plant::ResetSway(part);
  net::netSyncDOV2BifExecute(avatar, &create->bif, scene, 0);
  return made;
}
DETIP_NATIVE(sub_82308B30, _entityAvatarPinataBifPlantDOV2NetSyncExecuteCreate);

// _entityAvatarPinataBifPlantDOV2NetSyncGetSizeInBitsCreate(inst): the bits of the plant's create message.
uint32_t _entityAvatarPinataBifPlantDOV2NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst) {
  const uint32_t own = plant::PackBits(entityAvatarPinataBifPlantGetDOV2Pack());
  const uint32_t bif = net::netSyncDOV2BifGetSizeInBits(avatar_support::AsAvatar(inst)) + own;
  return plant::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersion2)) + plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersion2)) + bif;
}
DETIP_NATIVE(sub_82308D70, _entityAvatarPinataBifPlantDOV2NetSyncGetSizeInBitsCreate);

// _entityAvatarPinataBifPlantDOV2NetSyncGetParamsSizeCreate(params): the create params' size with the bif part's.
uint32_t _entityAvatarPinataBifPlantDOV2NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const plant::plantDOV2CreateParams_s*>(params);
  return plant::CreateParamsSize(&create->bif, static_cast<uint32_t>(offsetof(plant::plantDOV2CreateParams_s, bif)));
}
DETIP_NATIVE(sub_82308DC0, _entityAvatarPinataBifPlantDOV2NetSyncGetParamsSizeCreate);

}  // namespace detip::native::entity
