// pinataavatar_netsync, native: the net sync of a pinata avatar: whether it may sync, its create message (its size, the
// "can sell" bit, pack and unpack, and the avatar made from another box's message), and its instant destruction,
// sellability and health change messages.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/game/game.h"
#include "game/garden/garden_access.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/pinataavatar/pinataavatar_netsync.h"
#include "game/pinataavatar/pinataavatar_netsync_pending.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/pinatajuice/pinatajuice_netsync_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::pinataavatar {

namespace {

using entity::avatar_support::AsAvatar;
using entity::avatar_support::AsObj;
using entity::avatar_support::PinataAvatarOf;
using pinatajuice::netsync::EntryBits;

// The pinata packs these use (byte offsets into the pinata pack workspace): the can sell flag (the bool pack), the hit
// points, the impact's timer and the tag.
constexpr uint32_t kHitPointsPack = 0x0C0;
constexpr uint32_t kTimerPack = 0x0D0;

constexpr uint32_t kMsgCanSellBasedOnFoodSource = 269;
constexpr uint32_t kHrOutOfBounds = 0x80150103u;
constexpr uint32_t kPosBits = 42;  // two game ids, then the position
constexpr uint32_t kMsgImpactInstantDestruction = 193;
constexpr uint32_t kMsgModifySellability = 207;
constexpr uint32_t kMsgHealthChange = 229;
constexpr int32_t kCalloutInstantDestruction = 104;
constexpr uint32_t kAbilityCanSell = 9;
constexpr uint32_t kAbilitySellable = 122;
constexpr int32_t kTagNeverSellable = 757;
constexpr int32_t kTagOnSurface = 499;  // made standing on the garden's diggable surface
constexpr int32_t kNotTransmuted = 1;
constexpr uint32_t kPropertyNoRecord = 0x1;  // the create record is not kept

constexpr float kAboveSurface = 0.25f;  // 0x8212F904

// The answer to message 269: the food source the avatar stands on, null for none.
struct FoodSourceMsg {
  obj::objMsg_s header;
  Ptr<scene::scenePinataFoodSource_s> reply;
};

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &AsObj(avatar)->_id.complete;
}

// Whether a vector is the origin (a NaN is not).
bool IsOrigin(const ml::mlVec& vec) {
  return vec.x == 0.0f && vec.y == 0.0f && vec.z == 0.0f;
}

}  // namespace

// _pinataavatarNetSyncCreateExecute(obj, params): the avatar another box created, made here from its create params in
// the scene of their state: one of tag 499 set on the diggable surface first, then its transmute origin, velocity,
// model, hit points, sellability, interaction, owner's label, juice values and owner, a carrying user's cursor, the
// original owners' label, its placement, and its journal entry unlocked. Without the scene or with no hit points the
// record is dropped from the scene's properties instead. Returns the avatar, or null. (Retail reads the surface of a
// scene without a background from guest address 3712; natively the height is then left as sent.)
obj::objInst_s* _pinataavatarNetSyncCreateExecute([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  pinataavatarNetSyncCreateParams_s* create = reinterpret_cast<pinataavatarNetSyncCreateParams_s*>(params);
  app::appScene_s* scene = app::appSceneGetSceneInState(create->sceneState);
  if (scene == nullptr || !(static_cast<int32_t>(create->hitPoints) > 0)) {
    avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(create->generic.gameId.key);
    if (record != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(record, params);
    }
    return nullptr;
  }
  const obj::gameIdComplete_s* gameId = (create->generic.properties & kPropertyNoRecord) == 0 ? &create->generic.gameId : nullptr;
  if (create->tag == kTagOnSurface) {
    const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(scene);
    const diggablesurface::diggablesurfaceInst_s* surface = background != nullptr ? avatar::avatarInstGetDiggableSurface(background) : nullptr;
    if (surface != nullptr) {
      const float height = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &create->position);
      create->position.y = height + kAboveSurface;
    }
  }
  const garden::gardenMain_s* garden = scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene));
  const float clock = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
  avatar::avatarInst_s* avatar = support::supportPinataCreateGeneralForNet(scene, &create->position, &create->rotation, create->juice.gameScale, create->tag, create->juice.age, clock, create->juice.owner, gameId);
  if (avatar == nullptr) {
    return nullptr;
  }

  const int32_t transmutedFrom = create->juice.tagBeforeTransmute;
  if (transmutedFrom != kNotTransmuted) {
    support::supportPinataMsg_Send_CreatedByTransmute(avatar, transmutedFrom);
  }
  PinataAvatarOf(avatar)->velocity = create->velocity;
  support::supportPinataModelChangeModelSpecificById(avatar, static_cast<uint32_t>(create->juice.modelVersionId));
  pinataavatarImpactSetHitPointsFromLive(avatar, create->hitPoints, create->successionTimer);
  if (create->canSell == 0) {
    support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityCanSell, 0u);
    const bool sellable = create->canSell != 0 && create->tag != kTagNeverSellable;
    support::supportPinataMsg_Send_AbilityModify(avatar, kAbilitySellable, sellable ? 1u : 0u);
  }

  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  const uint32_t interactionPossible = create->juice.interactionPossible;
  juice->interactionPossible = interactionPossible;
  if (pinatajuice::netsync::SessionLetsSend()) {
    pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, interactionPossible, juice->floaticons.pulseActive);
  }
  if (create->juice.label.valid != 0) {
    support::supportPinataLabelSetOriginalOwnersLabel(avatar, reinterpret_cast<const support::supportPinataLabelRawData_s*>(create->juice.label.elements));
    support::supportPinataLabelApplyOriginalOwnersLabel(avatar);
  }
  juice->display.showMeter = create->juice.showMeter;
  pinatajuice::pinatajuiceNetSyncExtraValueExecute(juice, pinatajuice::AsExtraValues(&create->juice));
  juice->props = create->juice.props;
  pinatajuice::pinatajuiceSetOwner(juice, create->juice.owner);
  juice->speechevents.statusLocked = create->juice.notNew;
  juice->speechevents.unknown_1C[0] = create->juice.speechUnknown;
  cursor::cursorMainCarryNewRemoteItem(static_cast<uint8_t>(create->juice.carrierKey), avatar, create->juice.carrierToken, scene);

  // The original owners' label, when the signed in user is the one carrying the avatar.
  if (create->juice.carrierIsOwner != 0) {
    const uint32_t user = ui::uiSystemInstGetUserIndex();
    int8_t key = -1;
    if (live::liveUserGroupIsUserSet(user) != 0) {
      key = static_cast<int8_t>(live::liveUserGroupGetSessionKey(user, 0u));
    }
    if (create->juice.carrierKey == key) {
      support::supportPinataLabelNetSyncExecuteOrignalOwners();
    }
  }
  if (create->juice.notNew == 0 && create->juice.speechUnknown != 0) {
    support::supportPinataAvatarPlaceApplyDefaults(avatar, scene);
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(create->tag);
  return AsObj(avatar);
}
DETIP_NATIVE(sub_825155E0, _pinataavatarNetSyncCreateExecute);

// _pinataavatarNetSyncCanSync(obj): S_OK, or an error when the avatar is outside its scene's background box (S_OK
// without a scene).
uint32_t _pinataavatarNetSyncCanSync(const obj::objInst_s* inst) {
  const avatar::avatarInst_s* avatar = AsAvatar(inst);
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return 0;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (scene::sceneExtentTestBackgroundBoundingBox(app::appSceneGetExtent(scene), &pos) != 0) {
    return 0;
  }
  return kHrOutOfBounds;
}
DETIP_NATIVE(sub_82515210, _pinataavatarNetSyncCanSync);

// _pinataavatarNetSyncGetCreateSize(obj): the bits of the create message: the tag and the velocity flag, the velocity
// when it has one, the juice's create size, the hit points, the timer and the can sell flag.
uint32_t _pinataavatarNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatar::avatarInst_s* avatar = AsAvatar(inst);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  uint32_t size = net::netPackPinataGetPack(net::kPinataPackSupportPinataTag)->sizeInBits + 1;
  if (!IsOrigin(PinataAvatarOf(avatar)->velocity)) {
    size += net::netPackPinataGetPack(net::kPinataPackMoveVec)->sizeInBits;
  }
  const uint32_t juiceSize = pinatajuice::pinatajuiceNetSyncGetCreateSize(juice, 0u);
  return net::netPackPinataGetPack(kTimerPack)->sizeInBits + net::netPackPinataGetPack(kHitPointsPack)->sizeInBits + (juiceSize + size) + 1;
}
DETIP_NATIVE(sub_82515278, _pinataavatarNetSyncGetCreateSize);

// _pinataavatarNetSyncGetCreateParamsSize(params): the size of the create params (304 bytes).
uint32_t _pinataavatarNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(pinataavatarNetSyncCreateParams_s));
}
DETIP_NATIVE(sub_82515310, _pinataavatarNetSyncGetCreateParamsSize);

// pinataavatarNetSyncCompressCanSellBasedOnFoodSourceTo(avatar, buffer, offset): whether the avatar can be sold (asked
// with message 269: it can unless its food source is claimed) packed at *offset, which moves past it. (The original
// leaves the answer word as its frame had it; it is cleared here.)
void pinataavatarNetSyncCompressCanSellBasedOnFoodSourceTo(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset) {
  uint32_t canSell = 1;
  FoodSourceMsg msg;
  obj::objMsgInit(&msg.header, kMsgCanSellBasedOnFoodSource);
  msg.reply = nullptr;
  obj::objInstSendMsg(AsObj(avatar), &msg.header);
  const scene::scenePinataFoodSource_s* answer = msg.reply;
  if (answer != nullptr) {
    canSell = answer->claimedBy == nullptr ? 1u : 0u;
  }
  const net::netPackInst_s* pack = net::netPackPinataGetPack(net::kPinataPackBool);
  const uint32_t value = canSell != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &value, 0u, *offset);
  *offset += EntryBits(pack);
}
DETIP_NATIVE(sub_825158E8, pinataavatarNetSyncCompressCanSellBasedOnFoodSourceTo);

// _pinataavatarNetSyncPackCreate(obj, buffer, offset): what a remote box needs to create the avatar, packed at *offset:
// its tag, whether it has a velocity and then the velocity, its juice's create data, its hit points and timer, and
// whether it can be sold.
void _pinataavatarNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = AsAvatar(inst);
  pinataavatarInst_s* part = PinataAvatarOf(avatar);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  const net::netPackInst_s* tagPack = net::netPackPinataGetPack(net::kPinataPackSupportPinataTag);
  const net::netPackInst_s* boolPack = net::netPackPinataGetPack(net::kPinataPackBool);
  const net::netPackInst_s* hitPointsPack = net::netPackPinataGetPack(kHitPointsPack);
  const net::netPackInst_s* timerPack = net::netPackPinataGetPack(kTimerPack);
  uint32_t value = static_cast<uint32_t>(avatar->_pinata.tag);
  net::netPackInstCompressTo(tagPack, buffer, &value, 0u, *offset);
  *offset += EntryBits(tagPack);
  const ml::mlVec& velocity = part->velocity;
  value = IsOrigin(velocity) ? 0u : 1u;
  net::netPackInstCompressTo(boolPack, buffer, &value, 0u, *offset);
  *offset += EntryBits(boolPack);
  if (!IsOrigin(velocity)) {
    *offset += net::netPackPinataCompressAvatarMoveVecTo(buffer, &velocity, *offset);
  }
  pinatajuice::pinatajuiceNetSyncPackCreate(juice, avatar, buffer, offset, 0u);
  value = part->impact.hitPoints;
  net::netPackInstCompressTo(hitPointsPack, buffer, &value, 0u, *offset);
  *offset += EntryBits(hitPointsPack);
  const float timer = part->impact.successionTimer;
  net::netPackInstCompressTo(timerPack, buffer, &timer, 0u, *offset);
  *offset += EntryBits(timerPack);
  pinataavatarNetSyncCompressCanSellBasedOnFoodSourceTo(avatar, buffer, offset);
}
DETIP_NATIVE(sub_82515318, _pinataavatarNetSyncPackCreate);

// _pinataavatarNetSyncUnpackCreate(obj, params, buffer, offset): the create data of _pinataavatarNetSyncPackCreate read
// into the create params (a velocity not sent is zero).
void _pinataavatarNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  pinataavatarNetSyncCreateParams_s* create = reinterpret_cast<pinataavatarNetSyncCreateParams_s*>(params);
  const net::netPackInst_s* tagPack = net::netPackPinataGetPack(net::kPinataPackSupportPinataTag);
  const net::netPackInst_s* hitPointsPack = net::netPackPinataGetPack(kHitPointsPack);
  const net::netPackInst_s* timerPack = net::netPackPinataGetPack(kTimerPack);
  uint32_t hasVelocity = 0;
  net::netPackInstCompressFrom(tagPack, buffer, &create->tag, 0u, *offset);
  *offset += EntryBits(tagPack);
  *offset += net::netPackPinataCompressBoolFrom(buffer, &hasVelocity, *offset);
  if (hasVelocity != 0) {
    *offset += net::netPackPinataCompressAvatarMoveVecFrom(buffer, &create->velocity, *offset);
  } else {
    create->velocity = {};
  }
  pinatajuice::pinatajuiceNetSyncUnpackCreate(&create->juice, buffer, offset, 0u);
  net::netPackInstCompressFrom(hitPointsPack, buffer, &create->hitPoints, 0u, *offset);
  *offset += EntryBits(hitPointsPack);
  net::netPackInstCompressFrom(timerPack, buffer, &create->successionTimer, 0u, *offset);
  *offset += EntryBits(timerPack);
  *offset += net::netPackPinataCompressBoolFrom(buffer, &create->canSell, *offset);
}
DETIP_NATIVE(sub_825154B0, _pinataavatarNetSyncUnpackCreate);

// pinataavatarNetSyncSendImpactInstantDestruction(avatar, other, pos): message 193 to every member of the running
// session: the avatar's and the other's game ids and the impact position.
void pinataavatarNetSyncSendImpactInstantDestruction(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos) {
  uint8_t* buffer = pinatajuice::netsync::GetDataBuffer(0u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(other), net::kGameIdBits, 1u);
  const uint32_t bits = ml::mlNetPosCompressTo(buffer, pos, kPosBits, avatar->scene, 0) + kPosBits;
  pinatajuice::netsync::SendToSessionMembers(kMsgImpactInstantDestruction, buffer, bits);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82515998, pinataavatarNetSyncSendImpactInstantDestruction);

// pinataavatarNetSyncHandleImpactInstantDestruction(avatar, msg, offset): message 193 received: the impacting object
// found by its game id, then the avatar handles the instant destruction message (456: the other, the position, kind 8)
// and runs its instant destruction callout (104).
void pinataavatarNetSyncHandleImpactInstantDestruction(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = pinatajuice::netsync::UnpackLiveMsg(msg, offset);
  obj::gameIdComplete_s id{};
  ml::mlVec pos{};
  net::netPackCommonAvatarFrom(buffer, &id, net::kGameIdBits, 1u);
  avatar::avatarInst_s* other = game::gameIdFindOwner(&id, 1u, 1u);
  ml::mlNetPosCompressFrom(buffer, &pos, kPosBits, avatar->scene, 0);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
  support::supportPinataMsg_Send_ImpactInstantDestruction(avatar, other, &pos);
  avatar::avatarCalloutExec(&avatar->_callout, kCalloutInstantDestruction, nullptr, nullptr, avatar, avatar);
}
DETIP_NATIVE(sub_82515B18, pinataavatarNetSyncHandleImpactInstantDestruction);

// pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar, canSell): message 207 to every member of the running
// session: the avatar's game id and whether it can be sold.
void pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar::avatarInst_s* avatar, uint32_t canSell) {
  uint8_t* buffer = pinatajuice::netsync::GetDataBuffer(0u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 1u);
  const net::netPackInst_s* pack = net::netPackPinataGetPack(net::kPinataPackBool);
  const uint32_t value = canSell != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &value, 0u, net::kGameIdBits);
  const uint32_t bits = EntryBits(pack) + net::kGameIdBits;
  pinatajuice::netsync::SendToSessionMembers(kMsgModifySellability, buffer, bits);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82515C38, pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource);

// pinataavatarNetSyncHandleModifySellabilityBasedOnFoodSource(avatar, msg, offset): message 207 received: the avatar's
// can sell ability set to it, and its sellable ability too unless the avatar's tag is 757. (The flag the original reads
// into a frame word it does not clear first is cleared here.)
void pinataavatarNetSyncHandleModifySellabilityBasedOnFoodSource(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = pinatajuice::netsync::UnpackLiveMsg(msg, offset);
  uint32_t canSell = 0;
  net::netPackPinataCompressBoolFrom(buffer, &canSell, net::kGameIdBits);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityCanSell, canSell);
  const bool sellable = canSell != 0 && PinataAvatarOf(avatar)->juice.tag != kTagNeverSellable;
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilitySellable, sellable ? 1u : 0u);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82515DC0, pinataavatarNetSyncHandleModifySellabilityBasedOnFoodSource);

// pinataavatarNetSyncSendHealthChange(avatar, healthy): on a box that is no client of session 0, message 229 to every
// member of the running session: the avatar's game id and the flag.
void pinataavatarNetSyncSendHealthChange(avatar::avatarInst_s* avatar, uint32_t healthy) {
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  uint8_t* buffer = pinatajuice::netsync::GetDataBuffer(0u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0u, 1u);
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, healthy, net::kGameIdBits) + net::kGameIdBits;
  pinatajuice::netsync::SendToSessionMembers(kMsgHealthChange, buffer, bits);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82515E90, pinataavatarNetSyncSendHealthChange);

}  // namespace detip::native::pinataavatar
