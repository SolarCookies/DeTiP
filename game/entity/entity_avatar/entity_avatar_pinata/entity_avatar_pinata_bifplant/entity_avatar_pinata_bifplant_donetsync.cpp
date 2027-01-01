// entity_avatar_pinata_bifplant_donetsync, native: the plant as a digital object, version 1 of its create message: the
// pinata avatar's, the plant's own fields, its bif parts, water level and lifespan.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_net.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr uint32_t kVersion1 = 1;

// What version 1 packs the plant with: the plant's pack, the net module's version 1 bif part packers, the water level's
// pack and the lifespan's version 1 packers.
plant::CreateVersion Version() {
  return {entityAvatarPinataBifPlantGetDOV1Pack(), net::netSyncDOV1BifPack, net::netSyncDOV1BifUnpack, platform::online::netPackPinataGetLevelPack(kVersion1), bif::bifLifespanDOV1NetSyncCompressTo, bif::bifLifespanDOV1NetSyncCompressFrom};
}

}  // namespace

// _entityAvatarPinataBifPlantDOV1NetSyncPackCreate(inst, buffer, offset): the plant's part of the create message.
void _entityAvatarPinataBifPlantDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  plant::PackCreate(Version(), avatar, BifPlantOf(avatar), buffer, offset, [](auto&, uint32_t) {});
}
DETIP_NATIVE(sub_823080F0, _entityAvatarPinataBifPlantDOV1NetSyncPackCreate);

// _entityAvatarPinataBifPlantDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the plant's part read into params.
void _entityAvatarPinataBifPlantDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<plant::plantDOV1CreateParams_s*>(params);
  plant::UnpackCreate(Version(), inst, &create->bifBits, &create->part, &create->bif, buffer, offset, [](auto&) {});
}
DETIP_NATIVE(sub_823082C8, _entityAvatarPinataBifPlantDOV1NetSyncUnpackCreate);

// _entityAvatarPinataBifPlantDOV1NetSyncExecuteCreate(obj, params): the pinata avatar made, then (in the scene the
// params name) the plant's fields, water level, lifespan, sway and bif parts applied. Returns the plant, or null.
obj::objInst_s* _entityAvatarPinataBifPlantDOV1NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<plant::plantDOV1CreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  app::appScene_s* scene = appSceneGetSceneInState(plant::DOV1SceneState(create));
  if (scene == nullptr) {
    return nullptr;
  }
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(avatar);
  entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar);
  plant::ExecuteFields(part, &create->part);
  plant::ExecuteLevelAndLifespan(part, &create->part);
  plant::ResetSway(part);
  net::netSyncDOV1BifExecute(avatar, &create->bif, scene, 0);
  return made;
}
DETIP_NATIVE(sub_82308490, _entityAvatarPinataBifPlantDOV1NetSyncExecuteCreate);

// _entityAvatarPinataBifPlantDOV1NetSyncGetSizeInBitsCreate(inst): the bits of the plant's create message.
uint32_t _entityAvatarPinataBifPlantDOV1NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst) {
  const uint32_t own = plant::PackBits(entityAvatarPinataBifPlantGetDOV1Pack());
  const uint32_t bif = net::netSyncDOV1BifGetSizeInBits(avatar_support::AsAvatar(inst)) + own;
  return plant::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersion1)) + plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersion1)) + bif;
}
DETIP_NATIVE(sub_823086A0, _entityAvatarPinataBifPlantDOV1NetSyncGetSizeInBitsCreate);

// _entityAvatarPinataBifPlantDOV1NetSyncGetParamsSizeCreate(params): the create params' size with the bif part's.
uint32_t _entityAvatarPinataBifPlantDOV1NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const plant::plantDOV1CreateParams_s*>(params);
  return plant::CreateParamsSize(&create->bif, static_cast<uint32_t>(offsetof(plant::plantDOV1CreateParams_s, bif)));
}
DETIP_NATIVE(sub_823086F0, _entityAvatarPinataBifPlantDOV1NetSyncGetParamsSizeCreate);

}  // namespace detip::native::entity
