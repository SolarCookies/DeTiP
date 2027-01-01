// entity_avatar_pinata_prop_netsync, native: a garden prop over the network: its create message (mode, its particles
// flag and, for the disco lamp, its sweep), its mode changes, and the money players throw into a wishing well.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_net.h"
#include "game/live/live_session/live_session_send.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_sweet.h"

namespace detip::native::player {

// playerCreditsGetCanAfford(player, amount) (sub_8252BAC0). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
int32_t playerCreditsGetCanAfford(playerInst_s* player, uint32_t cost);

}  // namespace detip::native::player

namespace detip::native::entity {

using namespace prop_net;
using avatar::avatarInst_s;

namespace {

constexpr int32_t kModeThrowing = kPropModeWishingWellUsed;
constexpr int32_t kModeTaken = 13;  // a create in this mode is made in mode 11
constexpr int32_t kModeTakenAs = 11;
constexpr uint32_t kMsgMode = 226;
constexpr uint32_t kMsgMoneyRequest = 230;
constexpr uint32_t kMsgMoneyThrown = 231;
constexpr uint32_t kAbilityThrowMoney = 21;
constexpr uint32_t kSfxChannelThrow = 2;
constexpr uint32_t kChannelHost = 6;
constexpr float kTimerStep = 2000.0f;     // 0x82161C98
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};                    // mlVecConstOrigin, 0x820EB760
constexpr scene::scenePinataSearchFlags_s kTotemFilter = {0, 0, 0};  // 0x820DA08C

// The local user's session key, -1 without a live user group (as the home's request does).
uint32_t LocalSessionKeyRaw() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupGetMember(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, 0u);
}

// The throw heard: the well's money set and its throw sound played.
void ThrowIntoWell(avatarInst_s* prop, uint32_t amount) {
  PropOf(prop)->wishingWell.coinInput = static_cast<int32_t>(amount);
  avatar::avatarSfxRequestExecDefault(prop, kSfxChannelThrow, PropWellCues(prop)->throwCue, 0u, 0u, 0u, 1.0f);
}

// A wishing well message: the prop's game id, the amount and a session key (sign extended from its byte); the bits.
uint32_t PackAmountAndKey(uint8_t* buffer, avatarInst_s* prop, uint32_t amount, uint32_t key) {
  PackGameId(buffer, prop);
  uint32_t value = amount;
  CompressTo(AmountPack(), buffer, &value, 0u, kGameIdBits);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  const uint32_t bits = PackBits(AmountPack()) + kGameIdBits;
  netPackInst_s* keyPack = platform::online::liveMsgsGetSessionKeyPack();
  CompressTo(keyPack, buffer, &value, 0u, bits);
  return FirstEntryBits(keyPack) + bits;
}

// A wishing well message read: the amount and the session key.
void UnpackAmountAndKey(const uint8_t* buffer, uint32_t* amount, uint8_t* key) {
  CompressFrom(AmountPack(), buffer, amount, 0u, kGameIdBits);
  net::netPackCommonCompressSessionKeyFrom(buffer, key, PackBits(AmountPack()) + kGameIdBits);
}

}  // namespace

// _entityAvatarPinataPropNetSyncGetCreateSize(prop): the pack, and the lamp's pack for the disco lamp.
uint32_t _entityAvatarPinataPropNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = PackBits(platform::online::netPackPinataPropGetCreatePack());
  if (avatar_support::AsAvatar(inst)->_pinata.tag != kPropTagDiscoLamp) {
    return bits;
  }
  return PackBits(platform::online::netPackPinataPropGetLampPack()) + bits;
}
DETIP_NATIVE(sub_82356018, _entityAvatarPinataPropNetSyncGetCreateSize);

// _entityAvatarPinataPropNetSyncPackCreate(prop, buffer, offset): the mode, the particles flag and whether it is the
// disco lamp, then the lamp's sweep (its flag, line and timer).
void _entityAvatarPinataPropNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* prop = avatar_support::AsAvatar(inst);
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  netPackInst_s* pack = platform::online::netPackPinataPropGetCreatePack();
  const int32_t mode = part->mode;
  const uint32_t isLamp = prop->_pinata.tag == kPropTagDiscoLamp ? 1u : 0u;
  CompressTo(pack, buffer, &mode, 0u, *offset);
  CompressTo(pack, buffer, &part->particlesOn, 1u, *offset);
  CompressTo(pack, buffer, &isLamp, 2u, *offset);
  *offset += PackBits(pack);
  if (isLamp == 0) {
    return;
  }
  netPackInst_s* lamp = platform::online::netPackPinataPropGetLampPack();
  CompressTo(lamp, buffer, &part->discoControl->on, 0u, *offset);
  CompressTo(lamp, buffer, &part->discoControl->scanLine, 1u, *offset);
  CompressTo(lamp, buffer, &part->discoControl->timer, 2u, *offset);
  *offset += PackBits(lamp);
}
DETIP_NATIVE(sub_82356040, _entityAvatarPinataPropNetSyncPackCreate);

// _entityAvatarPinataPropNetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params.
void _entityAvatarPinataPropNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataPropCreateParams_s*>(params);
  netPackInst_s* pack = platform::online::netPackPinataPropGetCreatePack();
  uint32_t isLamp = 0;
  CompressFrom(pack, buffer, &create->mode, 0u, *offset);
  CompressFrom(pack, buffer, &create->particlesOn, 1u, *offset);
  CompressFrom(pack, buffer, &isLamp, 2u, *offset);
  *offset += PackBits(pack);
  if (isLamp == 0) {
    return;
  }
  netPackInst_s* lamp = platform::online::netPackPinataPropGetLampPack();
  CompressFrom(lamp, buffer, &create->discoOn, 0u, *offset);
  CompressFrom(lamp, buffer, &create->discoScanLine, 1u, *offset);
  CompressFrom(lamp, buffer, &create->discoTimer, 2u, *offset);
  *offset += PackBits(lamp);
}
DETIP_NATIVE(sub_82356148, _entityAvatarPinataPropNetSyncUnpackCreate);

// entityAvatarPinataPropNetSyncSendMode(prop, mode): the session told the prop's new mode (from the host to everyone,
// flags 2; from a client, 0).
void entityAvatarPinataPropNetSyncSendMode(avatarInst_s* prop, uint32_t mode) {
  netPackInst_s* pack = platform::online::netPackPinataPropGetCreatePack();
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, prop);
  CompressTo(pack, buffer, &mode, 0u, kGameIdBits);
  const uint32_t bits = PackBits(pack) + kGameIdBits;
  const uint32_t flags = live::IsClient() ? 0u : 2u;
  platform::online::liveSessionGroupSendMessage(platform::online::liveSessionsGetByKey(0u), flags, 0xFFFFFFFFu, 1u, kMsgMode, 6u, 0u, buffer, bits, 0u);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823563E8, entityAvatarPinataPropNetSyncSendMode);

// entityAvatarPinataPropNetSyncHandleMode(prop, msg, offset): the prop takes the mode it is sent, unless it is the same,
// or (on the host) it is in mode 13 and is sent 11, or in mode 12 and is sent 10.
void entityAvatarPinataPropNetSyncHandleMode(avatarInst_s* prop, platform::online::liveMsg_s* msg, uint32_t offset) {
  int32_t mode = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  CompressFrom(platform::online::netPackPinataPropGetCreatePack(), buffer, &mode, 0u, kGameIdBits);
  const bool client = live::IsClient();
  bool keep = false;
  if (!client) {
    const int32_t current = PropOf(prop)->mode;
    keep = (current == kPropModeOff && mode == kPropModeTurningOff) || (current == kPropModeOn && mode == kPropModeTurningOn);
  }
  if (!keep && PropOf(prop)->mode != mode) {
    entityAvatarPinataPropSetMode(prop, static_cast<uint32_t>(mode));
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823564E8, entityAvatarPinataPropNetSyncHandleMode);

// entityAvatarPinataPropNetSyncSendWishingWellMoneyRequest(player, prop, amount): the host asked to let the player (its
// session key) throw `amount` into the well.
void entityAvatarPinataPropNetSyncSendWishingWellMoneyRequest(player::playerInst_s* player, avatarInst_s* prop, uint32_t amount) {
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t bits = PackAmountAndKey(buffer, prop, amount, player::playerInstGetKey(player));
  SendToHost(kMsgMoneyRequest, buffer, bits, kChannelHost);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823565D8, entityAvatarPinataPropNetSyncSendWishingWellMoneyRequest);

// entityAvatarPinataPropNetSyncHandleWishingWellMoneyRequest(prop, msg, offset): on the host, unless the well is busy
// (mode 14), the throw happens: its sound, its bonus items, mode 14, and everyone told who threw what.
void entityAvatarPinataPropNetSyncHandleWishingWellMoneyRequest(avatarInst_s* prop, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint32_t amount = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  UnpackAmountAndKey(buffer, &amount, &key);
  ReleaseDataBuffer(buffer);
  if (PropOf(prop)->mode == kModeThrowing) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  const uint32_t thrown = amount;
  ThrowIntoWell(prop, thrown);
  support::supportPinataWishingWellChooseBonusItems(prop, static_cast<int32_t>(thrown));
  entityAvatarPinataPropSetMode(prop, static_cast<uint32_t>(kModeThrowing));
  entityAvatarPinataPropNetSyncSendMoneyThrownIntoWishingWell(prop, thrown, key);
}
DETIP_NATIVE(sub_82356710, entityAvatarPinataPropNetSyncHandleWishingWellMoneyRequest);

// entityAvatarPinataPropNetSyncSendMoneyThrownIntoWishingWell(prop, amount, key): every session member told who (the
// session key) threw what into the well.
void entityAvatarPinataPropNetSyncSendMoneyThrownIntoWishingWell(avatarInst_s* prop, uint32_t amount, uint32_t key) {
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t bits = PackAmountAndKey(buffer, prop, amount, key);
  SendToSessionMembers(kMsgMoneyThrown, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82356838, entityAvatarPinataPropNetSyncSendMoneyThrownIntoWishingWell);

// entityAvatarPinataPropNetSyncHandleWishingWellMoneyThrown(prop, msg, offset): in a scene, the throw's sound and
// amount, and the money taken from the current player when the thrower was this box (and it can afford it).
void entityAvatarPinataPropNetSyncHandleWishingWellMoneyThrown(avatarInst_s* prop, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (prop->scene == nullptr) {
    return;
  }
  uint8_t key = 0;
  uint32_t amount = 0;
  ml::mlVec pos;
  avatar::avatarPosGet(prop, &pos);
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  UnpackAmountAndKey(buffer, &amount, &key);
  const uint32_t thrown = amount;
  ThrowIntoWell(prop, thrown);
  const uint32_t local = LocalSessionKeyRaw();
  if (static_cast<int8_t>(local) == static_cast<int8_t>(key)) {
    player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player::playerCreditsGetCanAfford(player, static_cast<int32_t>(thrown)) != 0) {
      player::playerCreditsDebit(player, thrown);
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823569E0, entityAvatarPinataPropNetSyncHandleWishingWellMoneyThrown);

// _entityAvatarPinataPropNetSyncCreateExecute(obj, params): a prop a session member made, in the scene of the params'
// state (none: nothing is made). A totem piece the scene already has one of is not made again. The pinata avatar is
// made in the scene for the length of this call; its wanted mode is the params' mode (13 taken as 11, written back to
// the params), its wishing well timer is put 2000 on, and its particles flag comes from the params. A wishing well
// already used (mode 14) is marked so, one not yet used gets ability 21; the disco lamp with a sweep starts it. Returns
// the prop, or null.
obj::objInst_s* _entityAvatarPinataPropNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<entityAvatarPinataPropCreateParams_s*>(params);
  app::appScene_s* scene = app::appSceneGetSceneInState(create->sceneState);
  if (scene == nullptr) {
    return nullptr;
  }
  if (support::supportPinataTagIsTotemPiece(create->tag) != 0) {
    // The original passes the filter in the distance's register (r8) and leaves the flags' (r9) as it was; natively
    // the filter goes in as the flags, with no distance.
    if (scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &kOrigin, create->tag, 0u, nullptr, &kTotemFilter, 0u, 0.0f) != nullptr) {
      return nullptr;
    }
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* prop = avatar_support::AsAvatar(made);
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  prop->scene = app::appSceneGetSceneInState(create->sceneState);
  if (create->mode == kModeTaken) {
    create->mode = kModeTakenAs;
  }
  const float timer = part->wishingWell.waitTimer;
  part->wantedMode = create->mode;
  part->wishingWell.waitTimer = timer + kTimerStep;
  part->particlesOn = create->particlesOn;
  const int32_t tag = prop->_pinata.tag;
  if (tag == kPropTagWishingWell) {
    if (create->mode == kModeThrowing) {
      part->wishingWell.playedCoinReactionSfx = 1;
    } else {
      support::supportPinataMsg_Send_AbilityModify(prop, kAbilityThrowMoney, 1u);
    }
  } else if (tag == kPropTagDiscoLamp && create->discoOn != 0) {
    entityAvatarPinataPropStartLightSweep(prop, create->discoScanLine, create->discoTimer);
  }
  prop->scene = nullptr;
  return made;
}
DETIP_NATIVE(sub_82356228, _entityAvatarPinataPropNetSyncCreateExecute);

}  // namespace detip::native::entity
