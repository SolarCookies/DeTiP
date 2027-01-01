// entity_avatar_pinata_fence_donetsync, native: the fence as a digital object, version 1 of its create message (the
// pinata avatar's and the fence's mode), and the egg's dino and dragon serialisers, which the source map puts here.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_net.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

using namespace fence_net;

constexpr uint32_t kVersion1 = 1;

// The pinata avatar's part of the version 1 create params (the guest's unpacked bytes: 272), then the fence's mode.
constexpr uint32_t kPinataAvatarDOV1ParamsSize = 272;

struct fenceDOV1CreateParams_s {
  uint8_t pinataavatar[kPinataAvatarDOV1ParamsSize];  // +0x000
  int32_t mode;                                       // +0x110
};

static_assert(sizeof(fenceDOV1CreateParams_s) == 276);

netPackInst_s* Pack() {
  return platform::online::netPackGetFenceCreatePack(kVersion1);
}

// The egg's dino part (8 bytes; entityAvatarPinataEggInst_Serialise's "dinoEgg") and dragon part (12 bytes;
// "dragonEgg") as their serialisers lay them out. The egg's own types name them; until the two are put together these
// layouts stand for them here.
struct EggDinoLayout {
  int32_t colour;        // +0x00
  uint8_t headSwitchId;  // +0x04
  uint8_t bodySwitchId;  // +0x05
  uint8_t tailSwitchId;  // +0x06
  uint8_t unknown_07;
};

struct EggDragonLayout {
  uint32_t isSet;      // +0x00
  uint8_t surface;     // +0x04
  uint8_t teethIndex;  // +0x05
  uint8_t wingsIndex;  // +0x06
  uint8_t headIndex;   // +0x07
  uint8_t backIndex;   // +0x08
  uint8_t tailIndex;   // +0x09
  uint8_t unknown_0A[2];
};

static_assert(sizeof(EggDinoLayout) == 8 && sizeof(EggDragonLayout) == 12 && offsetof(EggDragonLayout, tailIndex) == 9);

}  // namespace

// _entityAvatarPinataFenceDOV1NetSyncGetCreateSize(inst): the bits of the fence's pack.
uint32_t _entityAvatarPinataFenceDOV1NetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return PackBits(Pack());
}
DETIP_NATIVE(sub_823387C0, _entityAvatarPinataFenceDOV1NetSyncGetCreateSize);

// _entityAvatarPinataFenceDOV1NetSyncGetCreateParamsSize(params): the create params' size (276 bytes on the guest).
uint32_t _entityAvatarPinataFenceDOV1NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(fenceDOV1CreateParams_s));
}
DETIP_NATIVE(sub_823387D0, _entityAvatarPinataFenceDOV1NetSyncGetCreateParamsSize);

// _entityAvatarPinataFenceDOV1NetSyncPackCreate(inst, buffer, offset): the fence's mode packed at *offset.
void _entityAvatarPinataFenceDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const int32_t mode = FenceOf(avatar_support::AsAvatar(inst))->mode;
  platform::online::netPackInstCompressTo(Pack(), buffer, &mode, 0u, *offset);
  *offset += PackBits(Pack());
}
DETIP_NATIVE(sub_823387D8, _entityAvatarPinataFenceDOV1NetSyncPackCreate);

// _entityAvatarPinataFenceDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the fence's mode read into params.
void _entityAvatarPinataFenceDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<fenceDOV1CreateParams_s*>(params);
  platform::online::netPackInstCompressFrom(Pack(), buffer, &create->mode, 0u, *offset);
  *offset += PackBits(Pack());
}
DETIP_NATIVE(sub_82338840, _entityAvatarPinataFenceDOV1NetSyncUnpackCreate);

// _entityAvatarPinataFenceDOV1NetSyncCreateExecute(obj, params): the pinata avatar's version 1 create execute.
obj::objInst_s* _entityAvatarPinataFenceDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  return pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
}
DETIP_NATIVE(sub_823388A8, _entityAvatarPinataFenceDOV1NetSyncCreateExecute);

// entityAvatarPinataEggDino_Serialise(stream, dino) (name proposed): an egg's dino part: its colour (its result not
// kept), then the switch ids of its head, body and tail.
int32_t entityAvatarPinataEggDino_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDino_s* dino) {
  auto* part = reinterpret_cast<EggDinoLayout*>(dino);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(EggDinoLayout)));
  serialise::RWIntLeaveSuccess(stream, &part->colour, "colour");
  serialise::RWByte(stream, &part->headSwitchId, "headSwitchId");
  serialise::RWByte(stream, &part->bodySwitchId, "bodySwitchId");
  serialise::RWByte(stream, &part->tailSwitchId, "tailSwitchId");
  return 1;
}
DETIP_NATIVE(sub_823383E0, entityAvatarPinataEggDino_Serialise);

// entityAvatarPinataEggDragon_Serialise(stream, dragon) (name proposed): an egg's dragon part: whether it is set, its
// surface (its result not kept), and the indices of its teeth, wings, head, back and tail.
int32_t entityAvatarPinataEggDragon_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDragon_s* dragon) {
  auto* part = reinterpret_cast<EggDragonLayout*>(dragon);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(EggDragonLayout)));
  serialise::RWBool(stream, &part->isSet, "isSet");
  serialise::RWByteLeaveSuccess(stream, &part->surface, "surface");
  serialise::RWByte(stream, &part->teethIndex, "teethIndex");
  serialise::RWByte(stream, &part->wingsIndex, "wingsIndex");
  serialise::RWByte(stream, &part->headIndex, "headIndex");
  serialise::RWByte(stream, &part->backIndex, "backIndex");
  serialise::RWByte(stream, &part->tailIndex, "tailIndex");
  return 1;
}
DETIP_NATIVE(sub_82338560, entityAvatarPinataEggDragon_Serialise);

}  // namespace detip::native::entity
