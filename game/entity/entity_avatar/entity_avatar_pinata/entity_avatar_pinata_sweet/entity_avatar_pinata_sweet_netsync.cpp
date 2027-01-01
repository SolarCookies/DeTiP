// entity_avatar_pinata_sweet_netsync, native: a sweet over the network: its create message (the sweet part) and its
// creation, which for modes 6, 8 and 9 goes to the scene the params name instead; with the life sweet's create unpack.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_net.h"

namespace detip::native::entity {

using namespace sweet;

namespace {

// The sweet's own part of an object, and its create params as the support module reads them.
entityAvatarPinataSweetInst_s* SweetPart(obj::objInst_s* inst) {
  return SweetOf(avatar_support::AsAvatar(inst));
}

const entityAvatarPinataSweetInst_s* SweetPart(const obj::objInst_s* inst) {
  return SweetOf(avatar_support::AsAvatar(inst));
}

auto* SupportParams(obj::objNetSyncCreateParams_s* params) {
  return reinterpret_cast<support::supportPinataAvatarSweetCreateParams_s*>(params);
}

}  // namespace

// _entityAvatarPinataLifeSweetNetSyncUnpackCreate(obj, params, buffer, offset): the sweet part, then the juice's basic
// value into the params (+316).
void _entityAvatarPinataLifeSweetNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  support::supportPinataAvatarSweetNetSyncUnpackCreate(avatar_support::AsAvatar(inst), SupportParams(params), buffer, offset);
  UnpackAt(ValuePack(), buffer, &reinterpret_cast<entityAvatarPinataSweetCreateParams_s*>(params)->lifeValue, offset);
}
DETIP_NATIVE(sub_8234D568, _entityAvatarPinataLifeSweetNetSyncUnpackCreate);

// _entityAvatarPinataSweetNetSyncGetCreateSize(sweet): the sweet pack, plus the extra pack for tags 1375 to 1378.
uint32_t _entityAvatarPinataSweetNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const int32_t tag = SweetAvatarTag(&SweetPart(inst)->sweet);
  const uint32_t bits = PackBits(CreatePack());
  if (!HasTagPack(tag)) {
    return bits;
  }
  return PackBits(TagPack()) + bits;
}
DETIP_NATIVE(sub_8236ED40, _entityAvatarPinataSweetNetSyncGetCreateSize);

// _entityAvatarPinataSweetNetSyncGetCreateParamsSize(params) (name proposed): the create params of every sweet (324
// bytes, which hold no pointers).
uint32_t _entityAvatarPinataSweetNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return kSweetCreateParamsSize;
}
DETIP_NATIVE(sub_8236ED70, _entityAvatarPinataSweetNetSyncGetCreateParamsSize);

// _entityAvatarPinataSweetNetSyncPackCreate(sweet, buffer, offset): the sweet part's pack (a tail call).
void _entityAvatarPinataSweetNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  support::supportPinataAvatarSweetNetSyncPackCreate(avatar_support::AsAvatar(inst), &SweetPart(inst)->sweet, buffer, offset);
}
DETIP_NATIVE(sub_8236ED78, _entityAvatarPinataSweetNetSyncPackCreate);

// j_supportPinataAvatarSweetNetSyncUnpackCreate(obj, params, buffer, offset): a jump to the sweet part's unpack.
void j_supportPinataAvatarSweetNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  support::supportPinataAvatarSweetNetSyncUnpackCreate(avatar_support::AsAvatar(inst), SupportParams(params), buffer, offset);
}
DETIP_NATIVE(sub_8236ED90, j_supportPinataAvatarSweetNetSyncUnpackCreate);

// _entityAvatarPinataSweetNetSyncCreateExecute(obj, params): modes 6, 8 and 9 hand the create to the scene the params
// name (and return null); otherwise the pinata avatar is made and its sweet part set up. Returns it, or null.
obj::objInst_s* _entityAvatarPinataSweetNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const uint32_t mode = reinterpret_cast<const entityAvatarPinataSweetCreateParams_s*>(params)->mode;
  if (mode == 9 || mode == 8 || mode == 6) {
    HandToScene(params);
    return nullptr;
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  support::supportPinataAvatarSweetNetSyncCreateExecute(avatar_support::AsAvatar(made), &SweetPart(made)->sweet, SupportParams(params));
  return made;
}
DETIP_NATIVE(sub_8236ED98, _entityAvatarPinataSweetNetSyncCreateExecute);

}  // namespace detip::native::entity
