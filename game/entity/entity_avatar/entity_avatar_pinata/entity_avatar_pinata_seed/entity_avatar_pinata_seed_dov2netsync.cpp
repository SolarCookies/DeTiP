// entity_avatar_pinata_seed_dov2netsync, native: a seed as a digital object, version 2 of its create message: its
// modes, timer and health, and its food source (through the food source's own net pack) (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_dov2netsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_net.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kVersion2 = 2;
constexpr uint8_t kNoCarrier = 0xFE;

entityAvatarPinataSeedDOV2CreateParams_s* SeedParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataSeedDOV2CreateParams_s*>(params);
}

}  // namespace

// _entityAvatarPinataSeedDOV2NetSyncGetCreateSize(seed): the pack, two flags, and a session key's bits while it is
// selected by the cursor (which the message does not send).
uint32_t _entityAvatarPinataSeedDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = produce_net::PackBits(platform::online::netPackPinataGetSeedPack(kVersion2));
  if (SeedOf(avatar_support::AsAvatar(inst))->mode != kSeedModeSelectedByCursor) {
    return bits + 2u;
  }
  return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + bits + 2u;
}
DETIP_NATIVE(sub_8235BF68, _entityAvatarPinataSeedDOV2NetSyncGetCreateSize);

// _entityAvatarPinataSeedDOV2NetSyncGetCreateParamsSize(params): the version 2 create params' size (248 bytes on the
// guest).
uint32_t _entityAvatarPinataSeedDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataSeedDOV2CreateParams_s));
}
DETIP_NATIVE(sub_8235BFA8, _entityAvatarPinataSeedDOV2NetSyncGetCreateParamsSize);

// _entityAvatarPinataSeedDOV2NetSyncPackCreate(seed, buffer, offset): the six pack entries (its modes, timer and
// health), then its food source.
void _entityAvatarPinataSeedDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* seed = avatar_support::AsAvatar(inst);
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  seed_net::PackFields(platform::online::netPackPinataGetSeedPack(kVersion2), seed, &part->timer, &part->health, buffer, offset);
  seed_net::PackFoodSource(seed, buffer, offset);
}
DETIP_NATIVE(sub_8235BFB0, _entityAvatarPinataSeedDOV2NetSyncPackCreate);

// _entityAvatarPinataSeedDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params, which
// start without a carrier and still.
void _entityAvatarPinataSeedDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataSeedDOCreatePart_s& create = SeedParams(params)->seed;
  create.carrier = kNoCarrier;
  seed_net::UnpackFields(platform::online::netPackPinataGetSeedPack(kVersion2), &create.seed, &create.timer, &create.health, buffer, offset);
  seed_net::ClearVelocity(&create.seed);
  seed_net::UnpackFoodSource(&create.food, buffer, offset);
}
DETIP_NATIVE(sub_8235C0A8, _entityAvatarPinataSeedDOV2NetSyncUnpackCreate);

// _entityAvatarPinataSeedDOV2NetSyncCreateExecute(obj, params): the pinata avatar made from the params with its seed
// fields, a food source in the active scene when it had one (off its cube unless it could be eaten), and its mode.
// Returns it, or null.
obj::objInst_s* _entityAvatarPinataSeedDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  seed_net::DOExecute(avatar_support::AsAvatar(made), &SeedParams(params)->seed, app::appSceneGetActiveScene());
  return made;
}
DETIP_NATIVE(sub_8235C1C0, _entityAvatarPinataSeedDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
