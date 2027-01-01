// entity_avatar_pinata_seed_netsync, native: a seed over the network: its create message (its modes, health, plant on
// buy flag and food source), its creation, and the self seed and plant messages; with the vegetable's version 1 create
// params size, which stage 1 keeps here (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_netsync.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr uint32_t kVersionLive = 0;
constexpr float kNetTimer = 100000000.0f;  // 0x82161A0C: a seed made over the network does not wait to grow
constexpr uint32_t kMsgSelfSeed = 232;
constexpr uint32_t kMsgPlant = 233;

entityAvatarPinataSeedCreateParams_s* SeedParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<entityAvatarPinataSeedCreateParams_s*>(params);
}

// A message of only the seed's game id to every session member (the buffer taken as the original takes it, without
// clearing).
void SendIdOnly(avatarInst_s* seed, uint32_t messageId) {
  uint8_t* buffer = produce_net::GetDataBuffer(0u);
  produce_net::PackGameId(buffer, seed);
  produce_net::SendToSessionMembers(messageId, buffer, produce_net::kGameIdBits);
  produce_net::ReleaseDataBuffer(buffer);
}

}  // namespace

// _entityAvatarPinataSeedNetSyncGetCreateSize(seed): the pack and two flags.
uint32_t _entityAvatarPinataSeedNetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return produce_net::PackBits(platform::online::netPackPinataGetSeedPack(kVersionLive)) + 2u;
}
DETIP_NATIVE(sub_8235D390, _entityAvatarPinataSeedNetSyncGetCreateSize);

// _entityAvatarPinataSeedNetSyncGetCreateParamsSize(params): the create params' size (352 bytes on the guest).
uint32_t _entityAvatarPinataSeedNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataSeedCreateParams_s));
}
DETIP_NATIVE(sub_8235D3A8, _entityAvatarPinataSeedNetSyncGetCreateParamsSize);

// _entityAvatarPinataSeedNetSyncPackCreate(seed, buffer, offset): the six pack entries (its modes, health and plant on
// buy flag), then its food source.
void _entityAvatarPinataSeedNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* seed = avatar_support::AsAvatar(inst);
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  seed_net::PackFields(platform::online::netPackPinataGetSeedPack(kVersionLive), seed, &part->health, &part->plantOnBuy, buffer, offset);
  seed_net::PackFoodSource(seed, buffer, offset);
}
DETIP_NATIVE(sub_8235D3B0, _entityAvatarPinataSeedNetSyncPackCreate);

// _entityAvatarPinataSeedNetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params, which start
// still.
void _entityAvatarPinataSeedNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataSeedCreateParams_s* create = SeedParams(params);
  seed_net::UnpackFields(platform::online::netPackPinataGetSeedPack(kVersionLive), &create->seed, &create->health, &create->plantOnBuy, buffer, offset);
  seed_net::ClearVelocity(&create->seed);
  seed_net::UnpackFoodSource(&create->food, buffer, offset);
}
DETIP_NATIVE(sub_8235D4A8, _entityAvatarPinataSeedNetSyncUnpackCreate);

// _entityAvatarPinataSeedNetSyncCreateExecute(obj, params): modes 10, 13 and 14 hand the create to the scene record of
// the box the params name (and return null); otherwise the pinata avatar is made with its seed fields, its timer so long
// it never runs out, no timers started, a food source in the scene of the params' state when it had one (off its cube
// unless it could be eaten), launchable, and its mode; a seed in mode 0 also takes its wanted mode while it is briefly
// in that scene, when its juice has no owner. Returns it, or null. (Without a scene in the params' state the original
// reads the garden at guest address 18944; a native create has its scene.)
obj::objInst_s* _entityAvatarPinataSeedNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  entityAvatarPinataSeedCreateParams_s* create = SeedParams(params);
  const int32_t mode = create->seed.mode;
  if (mode == kSeedModeDie || mode == kSeedModeBeingEaten || mode == kSeedModeBeingHarvested) {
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
  avatarInst_s* seed = avatar_support::AsAvatar(made);
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  seed_net::TakeFields(seed, &create->seed, create->health);
  part->shouldStartTimer = 0;
  part->timer = kNetTimer;
  part->plantOnBuy = create->plantOnBuy;
  int32_t sceneState;
  std::memcpy(&sceneState, create->pinataavatar + kSeedParamsSceneState, sizeof(sceneState));
  seed_net::CreateFoodSource(seed, &create->food, app::appSceneGetSceneInState(sceneState));
  part->canBeLaunched = 1;
  _entityAvatarPinataSeedSetMode(seed, create->seed.mode);
  if (create->seed.mode != kSeedModeNone) {
    return made;
  }
  seed->scene = app::appSceneGetSceneInState(sceneState);
  if (static_cast<const pinatajuice::pinatajuiceInst_s*>(seed->_teamData.get())->owner == 0) {
    _entityAvatarPinataSeedSetMode(seed, part->wantedMode);
  }
  seed->scene = nullptr;
  return made;
}
DETIP_NATIVE(sub_8235D5B8, _entityAvatarPinataSeedNetSyncCreateExecute);

// entityAvatarPinataSeedNetSyncSendSelfSeed(seed): every session member told the seed seeded itself (live message 232).
void entityAvatarPinataSeedNetSyncSendSelfSeed(avatarInst_s* seed) {
  SendIdOnly(seed, kMsgSelfSeed);
}
DETIP_NATIVE(sub_8235D788, entityAvatarPinataSeedNetSyncSendSelfSeed);

// entityAvatarPinataSeedNetSyncSendPlant(seed) (name proposed, from its callers): every session member told the seed was
// planted (live message 233).
void entityAvatarPinataSeedNetSyncSendPlant(avatarInst_s* seed) {
  SendIdOnly(seed, kMsgPlant);
}
DETIP_NATIVE(sub_8235D8D0, entityAvatarPinataSeedNetSyncSendPlant);

// _entityAvatarPinataVegetableDOV1NetSyncGetCreateParamsSize(params): the vegetable's version 1 create params' size (340
// bytes on the guest).
uint32_t _entityAvatarPinataVegetableDOV1NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataVegetableDOV1CreateParams_s));
}
DETIP_NATIVE(sub_82377A78, _entityAvatarPinataVegetableDOV1NetSyncGetCreateParamsSize);

}  // namespace detip::native::entity
