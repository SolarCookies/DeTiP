// pinataavatar_donetsync, native: the pinata avatar as a dynamic object: the params sizes its class tables report, and
// version 1 of its create message (its size, pack, unpack and execute). Version 1 sends the tag, the velocity when it is
// not zero, the juice's own part, the impact's hit points and timer, and whether it can be sold.
//
// Nothing in retail sets up the version 1 pinata packs (net::netPackDOV1PinataGetWorkspace) or the juice's
// (pinatajuiceDOV1NetSyncGetPacks); they are read through pinatajuice_netsync.h's steps for a pack without entries.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/net/net_pack.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/pinataavatar/pinataavatar_netsync_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/pinatajuice/pinatajuice_netsync_pending.h"
#include "game/pinatajuice/pinatajuice_netsync_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinataobj/pinataobj.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::pinataavatar {

namespace {

using entity::avatar_support::AsAvatar;
using entity::avatar_support::AsObj;
using entity::avatar_support::PinataAvatarOf;
using pinatajuice::netsync::CompressFrom;
using pinatajuice::netsync::CompressTo;
using pinatajuice::netsync::EntryBits;

// The version 1 pinata packs this message uses: the hit points, the impact's timer, the tag and the velocity (one
// coordinate per entry).
constexpr uint32_t kHitPointsPack = 1;
constexpr uint32_t kTimerPack = 2;
constexpr uint32_t kTagPack = 3;
constexpr uint32_t kVelocityPack = 8;

constexpr uint32_t kAbilityCanSell = 9;
constexpr uint32_t kAbilitySellable = 122;
constexpr int32_t kTagNeverSellable = 757;

const net::netPackInst_s* Pack(uint32_t index) {
  return &net::netPackDOV1PinataGetWorkspace()->packs[index];
}

// Whether a vector is the origin (a NaN is not).
bool IsOrigin(const ml::mlVec& vec) {
  return vec.x == 0.0f && vec.y == 0.0f && vec.z == 0.0f;
}

// The label module's version 1 packs.
uint32_t LabelBits() {
  return reinterpret_cast<const net::netPackInst_s*>(net::netPackGetLabelDov1Pack())->sizeInBits;
}

uint32_t LabelElementBits() {
  return reinterpret_cast<const net::netPackInst_s*>(net::netPackGetLabelDov1ElementPack())->sizeInBits;
}

}  // namespace

// _pinataavatarDOV1NetSyncGetCreateSize(obj): the bits of the version 1 create message: the tag and a flag, the
// velocity when it is not zero, the label (its pack, and three elements when the juice shows one), the juice's packs and
// extra values, the hit points and the timer.
uint32_t _pinataavatarDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatar::avatarInst_s* avatar = AsAvatar(inst);
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  uint32_t position = Pack(kTagPack)->sizeInBits + 1u;
  if (!IsOrigin(PinataAvatarOf(avatar)->velocity)) {
    position += Pack(kVelocityPack)->sizeInBits;
  }
  const pinatajuice::pinatajuiceDOV1NetSyncPacks_s* juicePacks = pinatajuice::pinatajuiceDOV1NetSyncGetPacks();
  const uint32_t fixed = juicePacks->properties.sizeInBits + juicePacks->juice.sizeInBits;
  bool hasLabel = false;
  if (juice != nullptr) {
    hasLabel = juice->originalOwnersLabelData != nullptr;
    if (!hasLabel && juice->labelIsPlayerLabel != 0) {
      hasLabel = support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu) != nullptr;
    }
  }
  uint32_t labelBits = LabelBits();
  if (hasLabel) {
    labelBits += LabelElementBits() * 3u;
  }
  const uint32_t juiceBits = pinatajuice::pinatajuiceDOV1NetSync_mePinatajuiceNetSyncExtraValueGetCreateSize(juice);
  return juiceBits + Pack(kTimerPack)->sizeInBits + Pack(kHitPointsPack)->sizeInBits + labelBits + fixed + position + 1u;
}
DETIP_NATIVE(sub_82511F70, _pinataavatarDOV1NetSyncGetCreateSize);

// _pinataavatarDOV1NetSyncPackCreate(obj, buffer, offset): the version 1 create message packed at *offset, which moves
// past each part.
void _pinataavatarDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = AsAvatar(inst);
  pinataavatarInst_s* part = PinataAvatarOf(avatar);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  const uint32_t tag = static_cast<uint32_t>(avatar->_pinata.tag);
  CompressTo(Pack(kTagPack), buffer, &tag, 0u, *offset);
  const uint32_t afterTag = EntryBits(Pack(kTagPack)) + *offset;
  *offset = afterTag;
  const ml::mlVec& velocity = part->velocity;
  const int32_t sendVelocity = IsOrigin(velocity) ? 0 : 1;
  const uint32_t afterFlag = net::netPackDOV1PinataCompressBoolTo(buffer, sendVelocity, afterTag) + *offset;
  *offset = afterFlag;
  if (!IsOrigin(velocity)) {
    CompressTo(Pack(kVelocityPack), buffer, &velocity.x, 0u, afterFlag);
    CompressTo(Pack(kVelocityPack), buffer, &velocity.y, 1u, afterFlag);
    CompressTo(Pack(kVelocityPack), buffer, &velocity.z, 2u, afterFlag);
    *offset += Pack(kVelocityPack)->sizeInBits;
  }
  pinatajuice::pinatajuiceDOV1NetSyncPackCreate(juice, buffer, offset, 0u);
  const uint32_t hitPoints = part->impact.hitPoints;
  CompressTo(Pack(kHitPointsPack), buffer, &hitPoints, 0u, *offset);
  const uint32_t afterPoints = EntryBits(Pack(kHitPointsPack)) + *offset;
  *offset = afterPoints;
  const float timer = part->impact.successionTimer;
  CompressTo(Pack(kTimerPack), buffer, &timer, 0u, afterPoints);
  *offset += EntryBits(Pack(kTimerPack));
  pinataavatarNetSyncCompressCanSellBasedOnFoodSourceTo(avatar, buffer, offset);
}
DETIP_NATIVE(sub_82512058, _pinataavatarDOV1NetSyncPackCreate);

// _pinataavatarDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the version 1 create message unpacked from *offset
// into the create params; a velocity not sent is zero.
void _pinataavatarDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  pinataavatarDOV1NetSyncCreateParams_s* create = reinterpret_cast<pinataavatarDOV1NetSyncCreateParams_s*>(params);
  uint32_t sent = 0;
  CompressFrom(Pack(kTagPack), buffer, &create->tag, 0u, *offset);
  *offset += EntryBits(Pack(kTagPack));
  const uint32_t afterFlag = net::netPackDOV1PinataCompressBoolFrom(buffer, &sent, *offset) + *offset;
  *offset = afterFlag;
  ml::mlVec& velocity = create->velocity;
  if (sent != 0) {
    CompressFrom(Pack(kVelocityPack), buffer, &velocity.x, 0u, afterFlag);
    CompressFrom(Pack(kVelocityPack), buffer, &velocity.y, 1u, afterFlag);
    CompressFrom(Pack(kVelocityPack), buffer, &velocity.z, 2u, afterFlag);
    *offset += Pack(kVelocityPack)->sizeInBits;
  } else {
    velocity = {};
  }
  pinatajuice::pinatajuiceDOV1NetSyncUnpackCreate(&create->juice, buffer, offset, 0u);
  CompressFrom(Pack(kHitPointsPack), buffer, &create->hitPoints, 0u, *offset);
  const uint32_t afterPoints = EntryBits(Pack(kHitPointsPack)) + *offset;
  *offset = afterPoints;
  CompressFrom(Pack(kTimerPack), buffer, &create->successionTimer, 0u, afterPoints);
  *offset += EntryBits(Pack(kTimerPack));
  const uint32_t bits = net::netPackDOV1PinataCompressBoolFrom(buffer, &create->canSell, *offset);
  *offset += bits;
}
DETIP_NATIVE(sub_82512218, _pinataavatarDOV1NetSyncUnpackCreate);

// _pinataavatarDOV1NetSyncCreateExecute(obj, params): the avatar a version 1 create message describes made in the scene
// of its state, given its velocity, model, hit points, abilities, interaction, label and juice values. Returns it, or
// null. (Retail stores the juice's show meter word and applies the extra values without testing for a juice, which
// writes low guest memory for an avatar without one; natively both wait for a juice.)
obj::objInst_s* _pinataavatarDOV1NetSyncCreateExecute([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const pinataavatarDOV1NetSyncCreateParams_s* create = reinterpret_cast<const pinataavatarDOV1NetSyncCreateParams_s*>(params);
  app::appScene_s* scene = app::appSceneGetSceneInState(create->sceneState);
  if (scene == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* avatar = support::supportPinataCreateGeneralForNet(scene, &create->position, &create->rotation, create->juice.gameScale, create->tag, create->juice.age, create->juice.creationPlayedTime, create->juice.owner, nullptr);
  if (avatar == nullptr) {
    return nullptr;
  }
  PinataAvatarOf(avatar)->velocity = create->velocity;
  support::supportPinataModelChangeModelSpecificById(avatar, static_cast<uint32_t>(create->juice.modelVersionId));
  pinataavatarImpactSetHitPointsFromLive(avatar, create->hitPoints, create->successionTimer);
  if (create->canSell == 0) {
    support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityCanSell, 0u);
    const uint32_t sellable = (create->canSell != 0 && create->tag != kTagNeverSellable) ? 1u : 0u;
    support::supportPinataMsg_Send_AbilityModify(avatar, kAbilitySellable, sellable);
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (juice != nullptr) {
    const uint32_t possible = create->juice.interactionPossible;
    juice->interactionPossible = possible;
    if (pinatajuice::netsync::SessionLetsSend()) {
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, possible, juice->floaticons.pulseActive);
    }
  }
  if (create->juice.label.valid != 0) {
    support::supportPinataLabelSetOriginalOwnersLabel(avatar, reinterpret_cast<const support::supportPinataLabelRawData_s*>(create->juice.label.elements));
    support::supportPinataLabelApplyOriginalOwnersLabel(avatar);
  }
  if (juice != nullptr) {
    juice->display.showMeter = create->juice.showMeter;
    pinatajuice::pinatajuiceDOV1NetSyncExtraValueExecute(juice, pinatajuice::AsExtraValues(&create->juice));
  }
  return AsObj(avatar);
}
DETIP_NATIVE(sub_82512390, _pinataavatarDOV1NetSyncCreateExecute);

// _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize(params): the size of the version 2 create params of a fruit or
// a bud (260 bytes).
uint32_t _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entity::entityAvatarPinataFruitDOV2CreateParams_s));
}
DETIP_NATIVE(sub_823407D8, _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize);

// pinataavatarDOV2NetSyncGetCreateParamsSize(params) (name proposed): the size pinataavatarClassFuncInit (82511E18)
// reports, 272 bytes, the size of the version 1 create params.
uint32_t pinataavatarDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(pinataavatarDOV1NetSyncCreateParams_s));
}
DETIP_NATIVE(sub_82512050, pinataavatarDOV2NetSyncGetCreateParamsSize);

}  // namespace detip::native::pinataavatar
