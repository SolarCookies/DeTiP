// entity_avatar_pinata_egg_donetsync, native: the egg as a digital object, version 1 of its create message.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_support.h"

namespace detip::native::entity {

using namespace egg;

namespace {

// The pinata avatar's part of the version 1 create params (pinataavatarDOV2NetSyncGetCreateParamsSize, 82512050: 272
// bytes); the guest's unpacked bytes, as it has no native layout yet.
constexpr uint32_t kPinataAvatarParamsSize = 272;

// The egg's version 1 create params (308 bytes on the guest).
struct eggDOV1CreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  int32_t mode;                                   // +0x110 entry 0
  int32_t prevMode;                               // +0x114 entry 1
  float timer;                                    // +0x118 entry 2
  obj::gameIdComplete_s homeId;                   // +0x11C
  obj::gameIdComplete_s storkId;                  // +0x122
  uint32_t hasHome;                               // +0x128
  uint32_t hasFoodSource;                         // +0x12C
  uint32_t foodSourceOn;                          // +0x130
};

static_assert(sizeof(eggDOV1CreateParams_s) == 308);

platform::online::netPackInst_s* Pack() {
  return platform::online::netPackPinataEggGetDOV1Pack();
}

// A flag written by the version 1 bool pack at *offset, the offset moved past it; and read back.
void PackDOV1Flag(uint8_t* buffer, uint32_t value, uint32_t* offset) {
  *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, value, *offset);
}

void UnpackDOV1Flag(const uint8_t* buffer, uint32_t* result, uint32_t* offset) {
  *offset += net::netPackDOV1PinataCompressBoolFrom(buffer, result, *offset);
}

}  // namespace

// _entityAvatarPinataEggDOV1NetSyncGetCreateSize(inst): the bits of the egg's version 1 create message: its pack and
// a flag, its home's id when it has one, its stork's while carried, and two flag bits.
uint32_t _entityAvatarPinataEggDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const Egg* part = EggOf(avatar_support::AsAvatar(inst));
  uint32_t size = PackBits(Pack()) + 1u;
  if (part->targetHome.get() != nullptr) {
    size += kGameIdBits;
  }
  if (part->mode == kEggModeCarried) {
    size += kGameIdBits;
  }
  return size + 2u;
}
DETIP_NATIVE(sub_82332DE8, _entityAvatarPinataEggDOV1NetSyncGetCreateSize);

// _entityAvatarPinataEggDOV1NetSyncPackCreate(egg, buffer, offset): its mode, previous mode and timer; its stork's id
// while carried; whether it has a home and the home's id; whether it has a food source and whether that is enabled.
void _entityAvatarPinataEggDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  Egg* part = EggOf(avatar_support::AsAvatar(inst));
  void* const fields[] = {&part->mode, &part->prevMode, &part->timer};
  PackFields(Pack(), buffer, fields, offset);
  if (part->mode == kEggModeCarried) {
    PackAvatarId(buffer, part->stork, offset);
  }
  PackDOV1Flag(buffer, part->targetHome.get() != nullptr ? 1u : 0u, offset);
  if (part->targetHome.get() != nullptr) {
    PackAvatarId(buffer, part->targetHome, offset);
  }
  scene::scenePinataFoodSource_s* source = part->foodSource;
  const uint32_t enabled = source != nullptr ? FoodSourceEnabled(source) : 0u;
  PackDOV1Flag(buffer, source != nullptr ? 1u : 0u, offset);
  PackDOV1Flag(buffer, enabled, offset);
}
DETIP_NATIVE(sub_82332E20, _entityAvatarPinataEggDOV1NetSyncPackCreate);

// _entityAvatarPinataEggDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataEggDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<eggDOV1CreateParams_s*>(params);
  void* const fields[] = {&create->mode, &create->prevMode, &create->timer};
  UnpackFields(Pack(), buffer, fields, offset);
  if (create->mode == kEggModeCarried) {
    UnpackAvatarId(buffer, &create->storkId, offset);
  }
  UnpackDOV1Flag(buffer, &create->hasHome, offset);
  if (create->hasHome != 0) {
    UnpackAvatarId(buffer, &create->homeId, offset);
  }
  UnpackDOV1Flag(buffer, &create->hasFoodSource, offset);
  UnpackDOV1Flag(buffer, &create->foodSourceOn, offset);
}
DETIP_NATIVE(sub_82332F70, _entityAvatarPinataEggDOV1NetSyncUnpackCreate);

// _entityAvatarPinataEggDOV1NetSyncCreateExecute(obj, params): the pinata avatar made, given its mode, previous mode
// and timer, its stork's id while carried and its home's id; with a food source it gets one in the garden's scene,
// disabled unless it was enabled. Returns the egg, or null.
obj::objInst_s* _entityAvatarPinataEggDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<eggDOV1CreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* egg = avatar_support::AsAvatar(made);
  Egg* part = EggOf(egg);
  SetMode(egg, create->mode, 0u);
  part->prevMode = create->prevMode;
  part->timer = create->timer;
  if (create->mode == kEggModeCarried) {
    CopyGameId(&part->storkId, &create->storkId);
  }
  if (create->hasHome != 0) {
    CopyGameId(&part->homeId, &create->homeId);
  }
  if (create->hasFoodSource == 0) {
    return made;
  }
  RestoreFoodSource(egg, app::appSceneGetSceneInState(kAppSceneGarden), create->foodSourceOn);
  return made;
}
DETIP_NATIVE(sub_82333090, _entityAvatarPinataEggDOV1NetSyncCreateExecute);

// The version 1 create params' size (native only, unmarked; the guest's table shares the fence's, 823388D0).
uint32_t entityAvatarPinataEggDOV1NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(eggDOV1CreateParams_s));
}

}  // namespace detip::native::entity
