// entity_avatar_pinata_seed_donetsync, native: a seed as a digital object, version 1 of its create message: its modes,
// timer and health, the cursor carrying it, and its food source (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_donetsync.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_net.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kVersion1 = 1;
constexpr uint8_t kNoCarrier = 0xFE;

entityAvatarPinataSeedDOV1CreateParams_s* SeedParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataSeedDOV1CreateParams_s*>(params);
}

}  // namespace

// _entityAvatarPinataSeedDOV1NetSyncGetCreateSize(seed): the pack, two flags, and the carrier's session key while it is
// selected by the cursor.
uint32_t _entityAvatarPinataSeedDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = produce_net::PackBits(platform::online::netPackPinataGetSeedPack(kVersion1));
  if (SeedOf(avatar_support::AsAvatar(inst))->mode != kSeedModeSelectedByCursor) {
    return bits + 2u;
  }
  return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + bits + 2u;
}
DETIP_NATIVE(sub_8235BB70, _entityAvatarPinataSeedDOV1NetSyncGetCreateSize);

// _entityAvatarPinataSeedDOV1NetSyncPackCreate(seed, buffer, offset): the six pack entries (its modes, timer and
// health), the carrying cursor while it is selected, then whether it has a food source and whether that can be eaten.
void _entityAvatarPinataSeedDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* seed = avatar_support::AsAvatar(inst);
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  seed_net::PackFields(platform::online::netPackPinataGetSeedPack(kVersion1), seed, &part->timer, &part->health, buffer, offset);
  if (part->mode == kSeedModeSelectedByCursor) {
    net::netPackDOV1PinataCompressCarryingCursor(seed, buffer, offset);
  }
  uint32_t has = 0;
  uint32_t enabled = 0;
  entityAvatarPinataSeedGetFoodSourceState(seed, &has, &enabled);
  *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, has, *offset);
  *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, enabled, *offset);
}
DETIP_NATIVE(sub_8235BBB0, _entityAvatarPinataSeedDOV1NetSyncPackCreate);

// _entityAvatarPinataSeedDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params, which
// start without a carrier and still.
void _entityAvatarPinataSeedDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataSeedDOCreatePart_s& create = SeedParams(params)->seed;
  create.carrier = kNoCarrier;
  seed_net::UnpackFields(platform::online::netPackPinataGetSeedPack(kVersion1), &create.seed, &create.timer, &create.health, buffer, offset);
  seed_net::ClearVelocity(&create.seed);
  if (create.seed.mode == kSeedModeSelectedByCursor) {
    *offset += net::netPackCommonCompressSessionKeyFrom(buffer, &create.carrier, *offset);
  }
  *offset += net::netPackDOV1PinataCompressBoolFrom(buffer, &create.food.hasFood, *offset);
  *offset += net::netPackDOV1PinataCompressBoolFrom(buffer, &create.food.foodOn, *offset);
}
DETIP_NATIVE(sub_8235BCE8, _entityAvatarPinataSeedDOV1NetSyncUnpackCreate);

// _entityAvatarPinataSeedDOV1NetSyncCreateExecute(obj, params): the pinata avatar made from the params with its seed
// fields, a food source in the scene of the params' state when it had one (off its cube unless it could be eaten), and
// its mode. Returns it, or null.
obj::objInst_s* _entityAvatarPinataSeedDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  entityAvatarPinataSeedDOV1CreateParams_s* create = SeedParams(params);
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kSeedParamsSceneState, sizeof(sceneState));
  seed_net::DOExecute(avatar_support::AsAvatar(made), &create->seed, app::appSceneGetSceneInState(sceneState));
  return made;
}
DETIP_NATIVE(sub_8235BE30, _entityAvatarPinataSeedDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
