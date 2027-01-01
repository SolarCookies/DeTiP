#pragma once

// entity_avatar_pinata_seed_net, native: what the seed's three create messages share (stage 1 repeats it in each net
// sync file): the six entries packed and unpacked, the fields a create sets; and what the net sync files call that has
// no native version yet. The net sync files need no scene, so they take the pinata avatar's net sync sets, the live
// sessions and the net packs from entity_avatar_pending.h (through entity_avatar_pinata_produce_net.h); the food source
// is read and switched off through the class's native only calls.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As
// in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::net {

// netPackDOV1PinataCompressCarryingCursor(avatar, buffer, offset) (sub_824F93D8): when a cursor carries the avatar, the
// cursor's session key written at *offset, which moves past it. (As in entity_avatar_pinata_vegetable_net.h.)
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::net

namespace detip::native::platform::online {

// netPackDOV1PinataCompressBoolTo(buffer, flag, extraOffset) (sub_824F9308) and netPackDOV1PinataCompressBoolFrom(buffer,
// flag, extraOffset) (sub_824F9368): a flag written or read; the bits it took. (As in
// entity_avatar_pinata_egg_pending.h.)
uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset);

// The live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908). Read inline. (As in
// entity_avatar_pinata_home_net.h.)
netPackInst_s* liveMsgsGetSessionKeyPack();

// The seed's create packs, six entries each (0x83DBDA40 live, 0x83DBDA14 version 1, 0x83DBDA24 version 2), set up by
// the pinata net code. Read inline.
netPackInst_s* netPackPinataGetSeedPack(uint32_t version);

}  // namespace detip::native::platform::online

namespace detip::native::scene {

// scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled) (sub_8253FF88): a food source's two flags written
// at *offset, which moves past them. (Native in game/scene/scene_pinata_foodsource.h, which cannot sit beside
// game/avatar/avatar_pending.h.)
void scenePinataFoodSourceNetSyncCompressTo(uint8_t* buffer, uint32_t* offset, uint32_t first, uint32_t second);

}  // namespace detip::native::scene

namespace detip::native::entity::seed_net {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

// The four mode entries, then two more (the live message's health and plant on buy flag, the digital object versions'
// timer and health), *offset moved past the pack.
inline void PackFields(const netPackInst_s* pack, avatarInst_s* seed, const void* fifth, const void* sixth, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  platform::online::netPackInstCompressTo(pack, buffer, &part->mode, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->wantedMode, 1, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->prevMode, 2, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &part->nextWantedMode, 3, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, fifth, 4, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, sixth, 5, *offset);
  *offset += produce_net::PackBits(pack);
}

// The same read into the create params, which start still.
inline void UnpackFields(const netPackInst_s* pack, entityAvatarPinataSeedCreatePart_s* params, void* fifth, void* sixth, const uint8_t* buffer, uint32_t* offset) {
  platform::online::netPackInstCompressFrom(pack, buffer, &params->mode, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->wantedMode, 1, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->prevMode, 2, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &params->nextWantedMode, 3, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, fifth, 4, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, sixth, 5, *offset);
  *offset += produce_net::PackBits(pack);
}

// The velocity a create's params start with.
inline void ClearVelocity(entityAvatarPinataSeedCreatePart_s* params) {
  params->velocity = {0.0f, 0.0f, 0.0f};
}

// The food source's two flags after the fields (the live and version 2 messages).
inline void PackFoodSource(avatarInst_s* seed, uint8_t* buffer, uint32_t* offset) {
  uint32_t has = 0;
  uint32_t enabled = 0;
  entityAvatarPinataSeedGetFoodSourceState(seed, &has, &enabled);
  scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, has, enabled);
}

inline void UnpackFoodSource(entityAvatarPinataSeedCreateFood_s* food, const uint8_t* buffer, uint32_t* offset) {
  *offset += net::netPackPinataCompressBoolFrom(buffer, &food->hasFood, *offset);
  *offset += net::netPackPinataCompressBoolFrom(buffer, &food->foodOn, *offset);
}

// The seed's food source in `scene` when it had one, taken off its cube unless it could be eaten.
inline void CreateFoodSource(avatarInst_s* seed, const entityAvatarPinataSeedCreateFood_s* food, app::appScene_s* scene) {
  if (food->hasFood == 0) {
    return;
  }
  entityAvatarPinataSeedCreateFoodSource(seed, scene);
  if (food->foodOn == 0) {
    entityAvatarPinataSeedDisableFoodSource(seed);
  }
}

// The modes a create sets, and its health with the juice health it gives.
inline void TakeFields(avatarInst_s* seed, const entityAvatarPinataSeedCreatePart_s* params, int32_t health) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  part->wantedMode = params->wantedMode;
  part->prevMode = params->prevMode;
  part->nextWantedMode = params->nextWantedMode;
  part->health = health;
  static_cast<pinatajuice::pinatajuiceInst_s*>(seed->_teamData.get())->health = SeedJuiceSize(health);
}

// What the digital object create executes do with the seed the pinata avatar's made: its mode (set before
// _entityAvatarPinataSeedSetMode, which then leaves it as it is), its fields, its timer, no timers started, its food
// source in `scene`, and its mode set.
inline void DOExecute(avatarInst_s* seed, const entityAvatarPinataSeedDOCreatePart_s* params, app::appScene_s* scene) {
  entityAvatarPinataSeedInst_s* part = SeedOf(seed);
  part->mode = params->seed.mode;
  TakeFields(seed, &params->seed, params->health);
  part->shouldStartTimer = 0;
  part->timer = params->timer;
  CreateFoodSource(seed, &params->food, scene);
  _entityAvatarPinataSeedSetMode(seed, params->seed.mode);
}

}  // namespace detip::native::entity::seed_net
