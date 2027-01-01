// pinataavatar_dov2netsync, native: the pinata avatar as a dynamic object, version 2 of its create message: its size,
// the tag and the juice's part packed and unpacked, the params' size, and the avatar made from them.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/garden/garden_access.h"
#include "game/net/net_pack.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/pinataavatar/pinataavatar_netsync_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags_raw.h"

namespace detip::native::pinataavatar {

namespace {

using entity::avatar_support::AsAvatar;
using entity::avatar_support::AsObj;

constexpr int32_t kNotTransmuted = 1;
constexpr int32_t kSceneStateActive = 1;
constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760

}  // namespace

// _pinataavatarDOV2NetSyncGetCreateSize(obj): the bits of the version 2 create message: the tag, the juice's two packs,
// its original label, the basic value, the six bonuses and the nine multipliers.
uint32_t _pinataavatarDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const pinatajuice::pinatajuiceDOV2NetSyncPacks_s* packs = pinatajuice::pinatajuiceDOV2NetSyncGetPacks();
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(AsAvatar(inst));
  const uint32_t fixed = packs->properties.sizeInBits + packs->juice.sizeInBits;
  const uint32_t header = net::netPackPinataGetPack(net::kPinataPackSupportPinataTag)->sizeInBits;
  const uint32_t label = support::supportPinataLabelNetSyncGetSizeJuicesOriginalLabel(juice) + fixed;
  const uint32_t parts = packs->multiplier.sizeInBits * pinatajuice::kValueMultiplierCount + packs->bonus.sizeInBits * pinatajuice::kValueBonusCount;
  return parts + packs->basicValue.sizeInBits + label + header;
}
DETIP_NATIVE(sub_82512530, _pinataavatarDOV2NetSyncGetCreateSize);

// _pinataavatarDOV2NetSyncGetCreateParamsSize(params): the size of the version 2 create params (200 bytes).
uint32_t _pinataavatarDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(pinataavatarDOV2NetSyncCreateParams_s));
}
DETIP_NATIVE(sub_82512598, _pinataavatarDOV2NetSyncGetCreateParamsSize);

// _pinataavatarDOV2NetSyncPackCreate(obj, buffer, offset): the avatar's tag written at *offset, then the juice's part.
void _pinataavatarDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = AsAvatar(inst);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  const net::netPackInst_s* tagPack = net::netPackPinataGetPack(net::kPinataPackSupportPinataTag);
  const uint32_t tag = static_cast<uint32_t>(avatar->_pinata.tag);
  net::netPackInstCompressTo(tagPack, buffer, &tag, 0u, *offset);
  *offset += pinatajuice::netsync::EntryBits(tagPack);
  pinatajuice::pinatajuiceDOV2NetSyncPackCreate(juice, avatar, buffer, offset, 0u);
}
DETIP_NATIVE(sub_825125A0, _pinataavatarDOV2NetSyncPackCreate);

// _pinataavatarDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the tag read into the params, then the juice's part.
void _pinataavatarDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  pinataavatarDOV2NetSyncCreateParams_s* create = reinterpret_cast<pinataavatarDOV2NetSyncCreateParams_s*>(params);
  const net::netPackInst_s* tagPack = net::netPackPinataGetPack(net::kPinataPackSupportPinataTag);
  net::netPackInstCompressFrom(tagPack, buffer, &create->tag, 0u, *offset);
  tags::TracePackedOwnTag();
  *offset += pinatajuice::netsync::EntryBits(tagPack);
  pinatajuice::pinatajuiceDOV2NetSyncUnpackCreate(&create->juice, buffer, offset, 0u);
}
DETIP_NATIVE(sub_82512618, _pinataavatarDOV2NetSyncUnpackCreate);

// _pinataavatarDOV2NetSyncCreateExecute(obj, params): the avatar made at the origin of the active scene from its create
// params (with the garden's clock), its transmute, model, owner's label and juice values applied. Returns it, or null.
obj::objInst_s* _pinataavatarDOV2NetSyncCreateExecute([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const pinataavatarDOV2NetSyncCreateParams_s* create = reinterpret_cast<const pinataavatarDOV2NetSyncCreateParams_s*>(params);
  app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateActive);
  if (scene == nullptr) {
    return nullptr;
  }
  const garden::gardenMain_s* garden = scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
  const float clock = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
  avatar::avatarInst_s* avatar = support::supportPinataCreateGeneralForNet(scene, &kOrigin, &create->rotation, create->juice.gameScale, create->tag, create->juice.age, clock, create->juice.owner, nullptr);
  if (avatar == nullptr) {
    return nullptr;
  }
  const int32_t transmutedFrom = create->juice.tagBeforeTransmute;
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (transmutedFrom != kNotTransmuted) {
    support::supportPinataMsg_Send_CreatedByTransmute(avatar, transmutedFrom);
  }
  support::supportPinataModelChangeModelSpecificById(avatar, static_cast<uint32_t>(create->juice.modelVersionId));
  if (create->juice.label.valid != 0) {
    support::supportPinataLabelSetOriginalOwnersLabel(avatar, reinterpret_cast<const support::supportPinataLabelRawData_s*>(create->juice.label.elements));
    support::supportPinataLabelApplyOriginalOwnersLabel(avatar);
  }
  pinatajuice::pinatajuiceDOV2NetSyncExtraValueExecute(juice, pinatajuice::AsExtraValues(&create->juice));
  return AsObj(avatar);
}
DETIP_NATIVE(sub_82512680, _pinataavatarDOV2NetSyncCreateExecute);

}  // namespace detip::native::pinataavatar
