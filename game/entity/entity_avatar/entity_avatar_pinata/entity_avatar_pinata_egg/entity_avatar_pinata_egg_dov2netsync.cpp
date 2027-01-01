// entity_avatar_pinata_egg_dov2netsync, native: the egg as a digital object, version 2 of its create message.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/tags/tags_raw.h"

namespace detip::native::entity {

using namespace egg;

namespace {

// The pinata avatar's part of the version 2 create params (_pinataavatarDOV2NetSyncGetCreateParamsSize, 82512598: 200
// bytes); the guest's unpacked bytes, as it has no native layout yet.
constexpr uint32_t kPinataAvatarParamsSize = 200;

// The egg's version 2 create params (244 bytes on the guest).
struct eggDOV2CreateParams_s {
  uint8_t pinataavatar[kPinataAvatarParamsSize];  // +0x000
  int32_t mode;                                   // +0x0C8 entry 0
  int32_t prevMode;                               // +0x0CC entry 1
  float timer;                                    // +0x0D0 entry 2
  uint32_t hasFoodSource;                         // +0x0D4
  uint32_t foodSourceOn;                          // +0x0D8
  uint32_t isWildcard;                            // +0x0DC
  int32_t wildcardId;                             // +0x0E0 entry 3
  uint32_t isTwin;                                // +0x0E4
  uint32_t isVariant;                             // +0x0E8
  int32_t variantIndex;                           // +0x0EC entry 4
  int32_t babyTag;                                // +0x0F0 through the pinata packs' +272
};

static_assert(sizeof(eggDOV2CreateParams_s) == 244);

platform::online::netPackInst_s* Pack() {
  return platform::online::netPackPinataEggGetDOV2Pack();
}

platform::online::netPackInst_s* BabyTagPack() {
  return platform::online::netPackPinataGetPack(kPackBabyTag);
}

}  // namespace

// _entityAvatarPinataEggDOV2NetSyncGetCreateSize(inst): the bits of the egg's version 2 create message: two packs and
// five flag bits.
uint32_t _entityAvatarPinataEggDOV2NetSyncGetCreateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return PackBits(BabyTagPack()) + PackBits(Pack()) + 5u;
}
DETIP_NATIVE(sub_823331C8, _entityAvatarPinataEggDOV2NetSyncGetCreateSize);

// _entityAvatarPinataEggDOV2NetSyncGetCreateParamsSize(params): the create params' size (244 bytes on the guest).
uint32_t _entityAvatarPinataEggDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(eggDOV2CreateParams_s));
}
DETIP_NATIVE(sub_823331E8, _entityAvatarPinataEggDOV2NetSyncGetCreateParamsSize);

uint32_t entityAvatarPinataEggDOV2BabyTagOffset() {
  return static_cast<uint32_t>(offsetof(eggDOV2CreateParams_s, babyTag));
}

uint32_t entityAvatarPinataEggDOV2ModeOffset() {
  return offsetof(eggDOV2CreateParams_s, mode);
}

// _entityAvatarPinataEggDOV2NetSyncPackCreate(egg, buffer, offset): its mode, previous mode, timer, wildcard id and
// variant index; whether it is a wildcard, a twin and a variant; its food source; its baby tag (stage 1 calls it the
// dino egg's word at +20).
void _entityAvatarPinataEggDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  Egg* part = EggOf(avatar_support::AsAvatar(inst));
  uint32_t local = 0;
  void* const fields[] = {&part->mode, &part->prevMode, &part->timer, &part->wildcardId, &part->variantIndex};
  PackFields(Pack(), buffer, fields, offset);
  PackFlag(buffer, &local, part->isWildcard != 0 ? 1u : 0u, offset);
  PackFlag(buffer, &local, part->isTwin != 0 ? 1u : 0u, offset);
  PackFlag(buffer, &local, part->isVariant != 0 ? 1u : 0u, offset);
  scene::scenePinataFoodSource_s* source = part->foodSource;
  const uint32_t enabled = source != nullptr ? FoodSourceEnabled(source) : 0u;
  scene::scenePinataFoodSourceNetSyncCompressTo(buffer, offset, source != nullptr ? 1u : 0u, enabled);
  local = static_cast<uint32_t>(part->babyTag);
  platform::online::netPackInstCompressTo(BabyTagPack(), buffer, &local, 0u, *offset);
  *offset += platform::online::netPackInstGetFirstEntryBits(BabyTagPack());
}
DETIP_NATIVE(sub_823331F0, _entityAvatarPinataEggDOV2NetSyncPackCreate);

// _entityAvatarPinataEggDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataEggDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<eggDOV2CreateParams_s*>(params);
  void* const fields[] = {&create->mode, &create->prevMode, &create->timer, &create->wildcardId, &create->variantIndex};
  UnpackFields(Pack(), buffer, fields, offset);
  for (uint32_t* flag : {&create->isWildcard, &create->isTwin, &create->isVariant, &create->hasFoodSource, &create->foodSourceOn}) {
    UnpackFlag(buffer, flag, offset);
  }
  platform::online::netPackInstCompressFrom(BabyTagPack(), buffer, &create->babyTag, 0u, *offset);
  tags::TracePackedOwnTag();  // a mod's species is what the egg is as much as its own tag
  *offset += platform::online::netPackInstGetFirstEntryBits(BabyTagPack());
}
DETIP_NATIVE(sub_823333B8, _entityAvatarPinataEggDOV2NetSyncUnpackCreate);

// _entityAvatarPinataEggDOV2NetSyncCreateExecute(obj, params): the pinata avatar made and given the params' fields;
// with a food source it gets one in the garden's scene, disabled unless it was enabled. Returns the egg, or null.
obj::objInst_s* _entityAvatarPinataEggDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<eggDOV2CreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* egg = avatar_support::AsAvatar(made);
  Egg* part = EggOf(egg);
  SetMode(egg, create->mode, 0u);
  part->prevMode = create->prevMode;
  part->timer = create->timer;
  part->isWildcard = create->isWildcard;
  part->wildcardId = create->wildcardId;
  part->isTwin = create->isTwin;
  part->isVariant = create->isVariant;
  part->variantIndex = create->variantIndex;
  part->babyTag = create->babyTag;
  if (create->hasFoodSource == 0) {
    return made;
  }
  RestoreFoodSource(egg, app::appSceneGetSceneInState(kAppSceneGarden), create->foodSourceOn);
  return made;
}
DETIP_NATIVE(sub_82333508, _entityAvatarPinataEggDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
