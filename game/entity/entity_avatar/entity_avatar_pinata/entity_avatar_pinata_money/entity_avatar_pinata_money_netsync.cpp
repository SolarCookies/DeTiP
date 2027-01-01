// entity_avatar_pinata_money_netsync, native: dropped money over the network: its create message (mode, two flags and,
// while it flies, its move), the collect request a player's box sends the host, and the host's word on who collects
// it.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money_net.h"

namespace detip::native::entity {

using namespace money;

namespace {

constexpr uint32_t kMsgCollectRequest = 190;
constexpr uint32_t kMsgCollect = 191;
constexpr uint32_t kChannelHost = 6;


netPackInst_s* CreatePack() {
  return platform::online::netPackPinataMoneyGetCreatePack();
}

// The cursor of a session key in the coin's scene (none outside one: the original asks of guest address 2280).
cursor::cursorInst_s* CursorOf(avatar::avatarInst_s* coin, uint8_t key) {
  app::appScene_s* scene = coin->scene;
  cursor::cursorMain_s* cursors = scene != nullptr ? cursor::cursorMainGetWorkspace(scene) : nullptr;
  return cursor::cursorMainGetCursor(cursors, key);
}

// The coin starts towards a collecting cursor.
void StartCollect(avatar::avatarInst_s* coin, cursor::cursorInst_s* cursor) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(coin);
  const float distance = avatar::avatarPosGetDistanceToPoint(coin, cursor::cursorInstGetPos(cursor));
  part->distance = distance;
  part->collector = cursor;
  part->canBeCollected = 0;
  entityAvatarPinataMoneySetMode(coin, kMoneyModeCollecting);
}

// A session key read from bit 21 of a received buffer.
uint8_t UnpackKey(const uint8_t* buffer) {
  uint8_t key = 0;
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, kGameIdBits);
  return key;
}

}  // namespace

// _entityAvatarPinataMoneyNetSyncGetCreateSize(money): the pack, and the move of flying money.
uint32_t _entityAvatarPinataMoneyNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = PackBits(CreatePack());
  if (MoneyOf(avatar_support::AsAvatar(inst))->mode != kMoneyModeFlying) {
    return bits;
  }
  return PackBits(MovePack()) + bits;
}
DETIP_NATIVE(sub_8234DCD0, _entityAvatarPinataMoneyNetSyncGetCreateSize);

// _entityAvatarPinataMoneyNetSyncGetCreateParamsSize(params): the create params (328 bytes, which hold no pointers).
uint32_t _entityAvatarPinataMoneyNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return kMoneyCreateParamsSize;
}
DETIP_NATIVE(sub_8234DCF8, _entityAvatarPinataMoneyNetSyncGetCreateParamsSize);

// _entityAvatarPinataMoneyNetSyncPackCreate(money, buffer, offset): the mode, collectable and credited entries of the
// pack, then the move of flying money.
void _entityAvatarPinataMoneyNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataMoneyInst_s* part = MoneyOf(avatar_support::AsAvatar(inst));
  const int32_t mode = part->mode;
  platform::online::netPackInstCompressTo(CreatePack(), buffer, &mode, 0u, *offset);
  uint32_t value = part->canBeCollected;
  platform::online::netPackInstCompressTo(CreatePack(), buffer, &value, 1u, *offset);
  value = part->givenToHelper;
  platform::online::netPackInstCompressTo(CreatePack(), buffer, &value, 2u, *offset);
  *offset += PackBits(CreatePack());
  if (mode == kMoneyModeFlying) {
    *offset += net::netPackPinataCompressAvatarMoveVecTo(buffer, &part->vp, *offset);
  }
}
DETIP_NATIVE(sub_8234DD00, _entityAvatarPinataMoneyNetSyncPackCreate);

// _entityAvatarPinataMoneyNetSyncUnpackCreate(obj, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataMoneyNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataMoneyCreateParams_s*>(params);
  uint32_t collectable = 0;
  uint32_t credited = 0;
  platform::online::netPackInstCompressFrom(CreatePack(), buffer, &create->mode, 0u, *offset);
  platform::online::netPackInstCompressFrom(CreatePack(), buffer, &collectable, 1u, *offset);
  create->canBeCollected = collectable;
  platform::online::netPackInstCompressFrom(CreatePack(), buffer, &credited, 2u, *offset);
  create->givenToHelper = credited;
  *offset += PackBits(CreatePack());
  if (create->mode == static_cast<uint32_t>(kMoneyModeFlying)) {
    *offset += net::netPackPinataCompressAvatarMoveVecFrom(buffer, &create->velocity, *offset);
  }
}
DETIP_NATIVE(sub_8234DDB8, _entityAvatarPinataMoneyNetSyncUnpackCreate);

// _entityAvatarPinataMoneyNetSyncCreateExecute(obj, params): modes 5 to 8 hand the create to the scene the params name
// (and return null); otherwise the pinata avatar is made in its mode with its flags, and flying money given its move.
// Returns it, or null.
obj::objInst_s* _entityAvatarPinataMoneyNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataMoneyCreateParams_s*>(params);
  const uint32_t mode = create->mode;
  if (mode == 8 || mode == 6 || mode == 5 || mode == 7) {
    avatar::netsync::avatarNetSyncScene_s* record = avatar::avatarNetSyncGetSceneFromParams(params->gameId.key);
    if (record != nullptr) {
      game::gameLiveSessionPropertiesRemoveRecord(record, params);
    }
    return nullptr;
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* coin = avatar_support::AsAvatar(made);
  entityAvatarPinataMoneyInst_s* part = MoneyOf(coin);
  entityAvatarPinataMoneySetMode(coin, create->mode);
  part->canBeCollected = create->canBeCollected;
  part->givenToHelper = create->givenToHelper;
  if (create->mode != static_cast<uint32_t>(kMoneyModeFlying)) {
    part->vp = {};
  } else {
    part->vp = create->velocity;
  }
  return made;
}
DETIP_NATIVE(sub_8234DE70, _entityAvatarPinataMoneyNetSyncCreateExecute);

// entityAvatarPinataMoneyNetSyncSendCollectRequest(cursor, money): the host asked to let the cursor (its session key)
// collect the money.
void entityAvatarPinataMoneyNetSyncSendCollectRequest(cursor::cursorInst_s* cursor, avatar::avatarInst_s* money) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, money);
  const uint32_t key = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(cursor::cursorInstGetSessionKey(cursor))));
  netPackInst_s* pack = platform::online::liveMsgsGetSessionKeyPack();
  platform::online::netPackInstCompressTo(pack, buffer, &key, 0u, kGameIdBits);
  SendToHost(kMsgCollectRequest, buffer, FirstEntryBits(pack) + kGameIdBits, kChannelHost);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8234DF50, entityAvatarPinataMoneyNetSyncSendCollectRequest);

// entityAvatarPinataMoneyNetSyncHandleCollectRequest(money, msg, offset): on the host, the asking cursor collects the
// money when it is still collectable and not credited.
void entityAvatarPinataMoneyNetSyncHandleCollectRequest(avatar::avatarInst_s* money, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  cursor::cursorInst_s* cursor = CursorOf(money, UnpackKey(buffer));
  const entityAvatarPinataMoneyInst_s* part = MoneyOf(money);
  if (cursor != nullptr && part->canBeCollected != 0 && part->givenToHelper == 0) {
    StartCollect(money, cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8234E058, entityAvatarPinataMoneyNetSyncHandleCollectRequest);

// entityAvatarPinataMoneyNetSyncSendCollect(money, key): every session member told which cursor (its session key)
// collects the money.
void entityAvatarPinataMoneyNetSyncSendCollect(avatar::avatarInst_s* money, uint32_t key) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, money);
  const uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  netPackInst_s* pack = platform::online::liveMsgsGetSessionKeyPack();
  platform::online::netPackInstCompressTo(pack, buffer, &value, 0u, kGameIdBits);
  SendToSessionMembers(kMsgCollect, buffer, FirstEntryBits(pack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8234E158, entityAvatarPinataMoneyNetSyncSendCollect);

// entityAvatarPinataMoneyNetSyncHandleCollect(money, msg, offset): the cursor named collects the money, when it is in a
// scene.
void entityAvatarPinataMoneyNetSyncHandleCollect(avatar::avatarInst_s* money, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (money->scene == nullptr) {
    return;
  }
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  cursor::cursorInst_s* cursor = CursorOf(money, UnpackKey(buffer));
  if (cursor != nullptr) {
    StartCollect(money, cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8234E2D0, entityAvatarPinataMoneyNetSyncHandleCollect);

}  // namespace detip::native::entity
