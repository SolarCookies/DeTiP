// entity_body_pinata_animal_donetsync, native: the animal body's net pack instances and its part of the pinata's
// version 1 net sync create: its fourteen initial movement speeds.

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_donetsync.h"

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/net/net_pack_init.h"
#include "game/pinataactor/pinataactor_accessory_types.h"

namespace detip::native::entity {

namespace {

using platform::online::netPackEntry_s;
using platform::online::netPackInst_s;

// netPackValueType_e (stage 1 game/ml/ml_net).
constexpr uint32_t kValueU32 = 1;
constexpr uint32_t kValueFloat = 2;

// The initial speeds: fourteen entries, one a word of statsActorMovementAnimSpeeds_s.
constexpr uint32_t kInitialSpeedsCount = 14;
constexpr uint32_t kKeysCount = 2;

static_assert(sizeof(stats::statsActorMovementAnimSpeeds_s) == kInitialSpeedsCount * sizeof(float));

// An entry of a pack as the executable holds it, before meNetPackSetValues works out its range, bits and mask.
constexpr netPackEntry_s U32Entry(uint32_t max) {
  return {kValueU32, 0, 0, 0, {0.0f, 0, 0}, {0.0f, 0, max}, {0.0f, 0, 0}};
}

constexpr netPackEntry_s FloatEntry(uint32_t bits, float max) {
  return {kValueFloat, bits, 0, 0, {0.0f, 0, 0}, {max, 0, 0}, {0.0f, 0, 0}};
}

constexpr netPackEntry_s SpeedEntry() {
  return FloatEntry(9, 6.0f);
}

// The entry tables, constant data of the original that the set up fills in: the live create's two keys (0x82BD4A98),
// the version 2 create's two keys (0x82BD55D8) and the fourteen initial speeds after them (0x82BD5640), each speed 0 to
// 6 in 9 bits.
netPackEntry_s g_createKeysEntries[kKeysCount] = {U32Entry(0xFFFF), U32Entry(3)};
netPackEntry_s g_dov2CreateKeysEntries[kKeysCount] = {U32Entry(0xFFFF), U32Entry(3)};
netPackEntry_s g_initialSpeedsEntries[kInitialSpeedsCount] = {
    SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(),
    SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(), SpeedEntry(),
};

// The pack instances (the guest's statics at 0x83DBDB28, 0x83DBDB38 and 0x83DBDBA8).
struct AnimalPacks {
  netPackInst_s initialSpeeds;
  netPackInst_s dov2CreateKeys;
  netPackInst_s createKeys;
};

AnimalPacks& Packs() {
  static AnimalPacks packs{};
  return packs;
}

// The speeds as the fourteen words the pack runs over.
float* SpeedWords(stats::statsActorMovementAnimSpeeds_s* speeds) {
  return &speeds->walk.tiptoeAnimSpeedMin;
}

}  // namespace

netPackInst_s* entityBodyPinataAnimalGetInitialSpeedsPack() {
  return &Packs().initialSpeeds;
}

netPackInst_s* entityBodyPinataAnimalGetCreateKeysPack() {
  return &Packs().createKeys;
}

netPackInst_s* entityBodyPinataAnimalGetDOV2CreateKeysPack() {
  return &Packs().dov2CreateKeys;
}

// What entityBodyPinataAnimalInitDataTable does (native only): the live create's keys (2 entries), the initial speeds
// (14) and the version 2 create's keys (2), in the original's order.
void entityBodyPinataAnimalNetSyncInitPacks() {
  AnimalPacks& packs = Packs();
  net::InitPack(&packs.createKeys, g_createKeysEntries, kKeysCount);
  net::InitPack(&packs.initialSpeeds, g_initialSpeedsEntries, kInitialSpeedsCount);
  net::InitPack(&packs.dov2CreateKeys, g_dov2CreateKeysEntries, kKeysCount);
}

// entityBodyPinataAnimalDOV1NetSyncPackInitialSpeeds(body, buffer, bitOffset): the body's fourteen initial speeds
// packed into buffer at the bit offset, which moves past them.
void entityBodyPinataAnimalDOV1NetSyncPackInitialSpeeds(entityBodyPinataAnimalInst_s* body, uint8_t* buffer, uint32_t* bitOffset) {
  const netPackInst_s* pack = entityBodyPinataAnimalGetInitialSpeedsPack();
  const float* speeds = SpeedWords(&body->pinataBody.initialSpeeds);
  for (uint32_t i = 0; i < kInitialSpeedsCount; ++i) {
    platform::online::netPackInstCompressTo(pack, buffer, &speeds[i], i, *bitOffset);
  }
  *bitOffset += pack->sizeInBits;
}
DETIP_NATIVE(sub_8237DB40, entityBodyPinataAnimalDOV1NetSyncPackInitialSpeeds);

// entityBodyPinataAnimalDOV1NetSyncUnpackInitialSpeeds(params, buffer, bitOffset): the fourteen initial speeds unpacked
// from buffer at the bit offset into the create parameters, the bit offset moved past them.
void entityBodyPinataAnimalDOV1NetSyncUnpackInitialSpeeds(pinataactor::pinataactorDOV1CreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset) {
  const netPackInst_s* pack = entityBodyPinataAnimalGetInitialSpeedsPack();
  for (uint32_t i = 0; i < kInitialSpeedsCount; ++i) {
    platform::online::netPackInstCompressFrom(pack, buffer, &params->initialSpeeds[i * sizeof(float)], i, *bitOffset);
  }
  *bitOffset += pack->sizeInBits;
}
DETIP_NATIVE(sub_8237DCC8, entityBodyPinataAnimalDOV1NetSyncUnpackInitialSpeeds);

}  // namespace detip::native::entity
