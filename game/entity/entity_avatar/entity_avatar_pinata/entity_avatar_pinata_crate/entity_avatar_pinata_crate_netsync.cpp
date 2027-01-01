// entity_avatar_pinata_crate_netsync, native: the crate's net sync (stage 1
// entity_avatar_pinata_crate/entity_avatar_pinata_crate_netsync.cpp): its packs, its create message and its creation,
// and the messages a crate sends and answers (packed and unmarked avatars, sending it on, its mode, message, item
// count, money and unpacking). The messages its handler unpacks inline live here too.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_net.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges.h"
#include "game/net/net_pack_init.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::entity {

using namespace crate;
using namespace crate::net;
using platform::online::liveMsg_s;
using platform::online::netPackCrateEntries;
using platform::online::netPackEntry_s;

namespace {

// The crate's live messages.
constexpr uint32_t kMsgAvatarPacked = 215;
constexpr uint32_t kMsgUnmarked = 217;
constexpr uint32_t kMsgRequestSendTo = 218;
constexpr uint32_t kMsgSendToResult = 219;
constexpr uint32_t kMsgMode = 220;
constexpr uint32_t kMsgNumItems = 221;
constexpr uint32_t kMsgStorageFlag = 222;
constexpr uint32_t kMsgMoneyLevel = 223;
constexpr uint32_t kMsgMessage = 224;
constexpr uint32_t kMsgUnpack = 225;

// Where the tag of a crate unit message starts: after the two game ids.
constexpr uint32_t kUnitTagOffset = 42;

// The flags a request to send carries to the send: make the stored params avatars, destroy when complete and destroy
// the contents (7).
constexpr uint32_t kRequestSendFlags = 7;

// The content tags a crate cannot be sent on with.
constexpr int32_t kContentNoSendA = 29;
constexpr int32_t kContentNoSendB = 32;

// The garden's own label the create message carries (the labels' +80, as the original reads it).
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(support::supportPinataLabelWorkspace_s, own) == 80);
#endif

// The crate's pack instances (0x83DBD760 the create, +16 the money, +32 the items, +48 the flags, +64 the mode).
struct CratePacks {
  netPackInst_s create;
  netPackInst_s money;
  netPackInst_s items;
  netPackInst_s flags;
  netPackInst_s mode;
};

CratePacks& Packs() {
  static CratePacks packs{};
  return packs;
}

// What the avatar packed and unmarked messages carry after the two game ids: the tag, the index and the crate's units.
struct CrateUnit {
  avatarInst_s* owner;  // the other avatar of the message, null when it is not here
  int32_t tag;
  uint32_t index;
  uint32_t count;
};

// The message the avatar packed and unmarked messages share: the target's and the other's game ids, the tag, the index
// and the crate's units, sent to every member of the running session.
void SendCrateUnit(avatarInst_s* target, avatarInst_s* other, int32_t tag, uint32_t index, avatarInst_s* crate, uint32_t messageId) {
  netPackInst_s* items = entityAvatarPinataCrateGetItemsPack();
  uint32_t local = 0;
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, target);
  native::net::netPackCommonAvatarTo(buffer, &other->objectInstance._id.complete, kGameIdBits, 1u);
  local = static_cast<uint32_t>(tag);
  CompressTo(TagPack(), buffer, &local, 0u, kUnitTagOffset);
  const uint32_t indexOffset = FirstEntryBits(TagPack()) + kUnitTagOffset;
  CompressTo(items, buffer, &index, 0u, indexOffset);
  local = CrateOf(crate)->storage.maxObj;
  const uint32_t countOffset = PackBits(items) + indexOffset;
  CompressTo(items, buffer, &local, 0u, countOffset);
  SendToSessionMembers(messageId, buffer, PackBits(items) + countOffset);
  ReleaseDataBuffer(buffer);
}

CrateUnit ReceiveCrateUnit(liveMsg_s* msg, uint32_t offset) {
  netPackInst_s* items = entityAvatarPinataCrateGetItemsPack();
  CrateUnit unit{};
  obj::gameIdComplete_s id{};
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  native::net::netPackCommonAvatarFrom(buffer, &id, kGameIdBits, 1u);
  unit.owner = game::gameIdFindOwner(&id, 1u, 1u);
  CompressFrom(TagPack(), buffer, &unit.tag, 0u, kUnitTagOffset);
  const uint32_t indexOffset = FirstEntryBits(TagPack()) + kUnitTagOffset;
  CompressFrom(items, buffer, &unit.index, 0u, indexOffset);
  CompressFrom(items, buffer, &unit.count, 0u, PackBits(items) + indexOffset);
  ReleaseDataBuffer(buffer);
  return unit;
}

// A crate's unit fields as a message carries them: the group (the tag), the units in use (the index) and the units.
void TakeCrateUnit(avatarInst_s* crate, const CrateUnit& unit) {
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  part->storage.storedTag = unit.tag;
  part->storage.numOfObj = unit.index;
  part->storage.maxObj = unit.count;
}

// A crate's game id and one of its words through the first entry of `pack`, sent to every member of the running
// session.
void SendField(avatarInst_s* crate, netPackInst_s* pack, const void* field, uint32_t messageId) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, crate);
  CompressTo(pack, buffer, field, 0u, kGameIdBits);
  SendToSessionMembers(messageId, buffer, PackBits(pack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}

}  // namespace

netPackInst_s* entityAvatarPinataCrateGetCreatePack() {
  return &Packs().create;
}

netPackInst_s* entityAvatarPinataCrateGetMoneyPack() {
  return &Packs().money;
}

netPackInst_s* entityAvatarPinataCrateGetItemsPack() {
  return &Packs().items;
}

netPackInst_s* entityAvatarPinataCrateGetFlagsPack() {
  return &Packs().flags;
}

netPackInst_s* entityAvatarPinataCrateGetModePack() {
  return &Packs().mode;
}

// entityAvatarPinataCrateNetsyncInitDataTables(): the crate's five packs over their entries.
void entityAvatarPinataCrateNetsyncInitDataTables() {
  CratePacks& packs = Packs();
  detip::native::net::InitPack(&packs.create, platform::online::netPackGetCrateEntries(netPackCrateEntries::kCreate), 6);
  detip::native::net::InitPack(&packs.money, platform::online::netPackGetCrateEntries(netPackCrateEntries::kMoney), 1);
  detip::native::net::InitPack(&packs.items, platform::online::netPackGetCrateEntries(netPackCrateEntries::kItems), 1);
  detip::native::net::InitPack(&packs.flags, platform::online::netPackGetCrateEntries(netPackCrateEntries::kFlags), 1);
  detip::native::net::InitPack(&packs.mode, platform::online::netPackGetCrateEntries(netPackCrateEntries::kMode), 1);
}
DETIP_NATIVE(sub_82328E00, entityAvatarPinataCrateNetsyncInitDataTables);

// _entityAvatarPinataCrateNetSyncPackCreate(inst, buffer, offset): the create pack's six entries (what it holds, its
// scene and tag, its wildcards and surprise), its mode and preferred mode through the mode pack, its units and units in
// use through the item pack, its cash and cash level through the money pack, its message, the tag of its first unit,
// its properties, the garden's own label and its sender's name.
void _entityAvatarPinataCrateNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* crate = avatar_support::AsAvatar(inst);
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  CratePacks& packs = Packs();
  int32_t stored[4] = {part->accessory.tag, part->accessory.colour, part->sceneId, part->tag};
  for (uint32_t i = 0; i < 4; ++i) {
    CompressTo(&packs.create, buffer, &stored[i], i, *offset);
  }
  CompressTo(&packs.create, buffer, &part->numWildcards, 4u, *offset);
  CompressTo(&packs.create, buffer, &part->surprise.surpriseType, 5u, *offset);
  auto next = [&](const netPackInst_s* bitsOf, const netPackInst_s* pack, const void* field) {
    *offset += PackBits(bitsOf);
    CompressTo(pack, buffer, field, 0u, *offset);
  };
  next(&packs.create, &packs.mode, &part->mode);
  next(&packs.mode, &packs.mode, &part->preferredMode);
  next(&packs.mode, &packs.items, &part->storage.maxObj);
  next(&packs.items, &packs.items, &part->storage.numOfObj);
  next(&packs.items, &packs.money, &part->cash);
  next(&packs.money, &packs.money, &part->readOnlyCashLevel);
  *offset += PackBits(&packs.money);
  native::net::netPackCommonStringUnicodeTo(part->message, kCrateMessageLength, buffer, offset);
  stored[3] = static_cast<int32_t>(part->storage.numOfObj) > 0 ? entityAvatarPinataCrateStorageGetTag(crate, 0u) : 0;
  CompressTo(TagPack(), buffer, &stored[3], 0u, *offset);
  *offset += FirstEntryBits(TagPack());
  CompressTo(&packs.flags, buffer, &part->properties, 0u, *offset);
  *offset += PackBits(&packs.flags);
  support::supportPinataLabelNetSyncPack(&garden::gardenMainGetLabels(garden::gardenMainGetGarden())->own.rawData, buffer, offset);
  native::net::netPackCommonStringUnicodeTo(part->from, kCrateFromLength, buffer, offset);
}
DETIP_NATIVE(sub_82328FC8, _entityAvatarPinataCrateNetSyncPackCreate);

// _entityAvatarPinataCrateNetSyncUnpackCreate(inst, params, buffer, offset): the same read into the create params.
void _entityAvatarPinataCrateNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<crateCreateParams_s*>(params);
  CratePacks& packs = Packs();
  int32_t stored[4] = {};
  CompressFrom(&packs.create, buffer, &stored[1], 0u, *offset);
  CompressFrom(&packs.create, buffer, &stored[0], 1u, *offset);
  CompressFrom(&packs.create, buffer, &stored[2], 2u, *offset);
  CompressFrom(&packs.create, buffer, &stored[3], 3u, *offset);
  CompressFrom(&packs.create, buffer, &create->numWildcards, 4u, *offset);
  CompressFrom(&packs.create, buffer, &create->surpriseType, 5u, *offset);
  create->accessoryColour = stored[0];
  create->accessoryTag = stored[1];
  create->sceneId = stored[2];
  create->tag = stored[3];
  auto next = [&](const netPackInst_s* bitsOf, const netPackInst_s* pack, void* field) {
    *offset += PackBits(bitsOf);
    CompressFrom(pack, buffer, field, 0u, *offset);
  };
  next(&packs.create, &packs.mode, &create->mode);
  next(&packs.mode, &packs.mode, &create->preferredMode);
  next(&packs.mode, &packs.items, &create->maxObj);
  next(&packs.items, &packs.items, &create->numOfObj);
  next(&packs.items, &packs.money, &create->cash);
  next(&packs.money, &packs.money, &create->readOnlyCashLevel);
  *offset += PackBits(&packs.money);
  native::net::netPackCommonStringUnicodeFrom(create->message, kCrateMessageLength, buffer, offset);
  CompressFrom(TagPack(), buffer, &create->topTag, 0u, *offset);
  *offset += FirstEntryBits(TagPack());
  CompressFrom(&packs.flags, buffer, &create->properties, 0u, *offset);
  *offset += PackBits(&packs.flags);
  support::supportPinataLabelNetSyncUnpack(&create->label, buffer, offset);
  native::net::netPackCommonStringUnicodeFrom(create->from, kCrateFromLength, buffer, offset);
}
DETIP_NATIVE(sub_82329258, _entityAvatarPinataCrateNetSyncUnpackCreate);

// _entityAvatarPinataCrateNetSyncCreateExecute(inst, params): the pinata avatar made, then its units, sender's name
// (its display refreshed), message, cash, surprise and what it holds, the original owner's label (applied when sent,
// and once more after), its mode and preferred mode (with what a loaded crate takes up) and its properties; a storage
// crate (tag 173 or 174) is told to the challenges. Returns it, or null.
obj::objInst_s* _entityAvatarPinataCrateNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const crateCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* crate = avatar_support::AsAvatar(made);
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  part->storage.maxObj = create->maxObj;
  part->storage.numOfObj = create->numOfObj;
  part->storage.storedTag = create->topTag;
  libcmt::wcsncpy_s(part->from, kCrateFromLength, create->from, kCrateFromLength - 1);
  entityAvatarPinataCrate_meRefreshNameDisplay(crate);
  libcmt::wcsncpy_s(part->message, kCrateMessageLength, create->message, kCrateMessageLength - 1);
  entityAvatarPinataCrateInstSetCash(crate, create->cash);
  part->surprise.surpriseType = create->surpriseType;
  part->readOnlyCashLevel = create->readOnlyCashLevel;
  part->accessory.tag = create->accessoryTag;
  part->accessory.colour = create->accessoryColour;
  part->sceneId = create->sceneId;
  part->tag = create->tag;
  part->numWildcards = create->numWildcards;
  if (create->label.valid != 0) {
    support::supportPinataLabelSetOriginalOwnersLabel(crate, reinterpret_cast<const support::supportPinataLabelRawData_s*>(create->label.elements));
    support::supportPinataLabelApplyOriginalOwnersLabel(crate);
  }
  support::supportPinataLabelApplyOriginalOwnersLabel(crate);
  part->mode = create->mode;
  part->preferredMode = create->preferredMode;
  _entityAvatarPinataCrateDoStuffWhenLoaded(crate);
  const int32_t tag = crate->_pinata.tag;
  part->properties = create->properties;
  if (tag == kTagCrateStore || tag == kTagCrateStore2) {
    scenecontrol::entitySceneControlPinataChallengesCrateCreated(crate);
  }
  return made;
}
DETIP_NATIVE(sub_823294C0, _entityAvatarPinataCrateNetSyncCreateExecute);

// entityAvatarPinataCrateNetSyncSendAvatarPacked(crate, avatar, tag, index): the crate's and the packed avatar's ids,
// the tag, index and the crate's units, sent to the session's members.
void entityAvatarPinataCrateNetSyncSendAvatarPacked(avatarInst_s* crate, avatarInst_s* avatar, int32_t tag, uint32_t index) {
  SendCrateUnit(crate, avatar, tag, index, crate, kMsgAvatarPacked);
}
DETIP_NATIVE(sub_823295F8, entityAvatarPinataCrateNetSyncSendAvatarPacked);

// entityAvatarPinataCrateNetSyncHandleAvatarPacked(crate, msg, offset): an avatar packed into the crate on another box:
// when it is here, the scene is told, the avatar marked packed and the crate takes the unit fields; its cursor markers
// are told either way. (The original returns what the last call leaves in r3, nothing it sets; natively 0.)
uint32_t entityAvatarPinataCrateNetSyncHandleAvatarPacked(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  const CrateUnit unit = ReceiveCrateUnit(msg, offset);
  if (unit.owner != nullptr) {
    support::supportPinataMsg_BroadcastToScene_AvatarPacked(unit.owner, crate);
    SetJuiceFlags(Juice(unit.owner), 0u, kJuicePacked);
    TakeCrateUnit(crate, unit);
  }
  entityAvatarPinataCrate_meTellCursorMarkers(crate);
  return 0;
}
DETIP_NATIVE(sub_823297E0, entityAvatarPinataCrateNetSyncHandleAvatarPacked);

// entityAvatarPinataCrateNetSyncSendUnmarked(avatar, crate, tag, index): the avatar's and its crate's ids, the tag,
// index and the crate's units, sent to the session's members.
void entityAvatarPinataCrateNetSyncSendUnmarked(avatarInst_s* avatar, avatarInst_s* crate, int32_t tag, uint32_t index) {
  SendCrateUnit(avatar, crate, tag, index, crate, kMsgUnmarked);
}
DETIP_NATIVE(sub_82329940, entityAvatarPinataCrateNetSyncSendUnmarked);

// entityAvatarPinataCrateNetSyncHandleUnmarked(avatar, msg, offset): the avatar taken out of its crate on another box:
// no longer marked packed (and told so), and the crate, when it is here, takes the unit fields and tells its cursor
// markers. Returns the unmarked message's result without the crate, else 0 (what the original leaves in r3 is nothing
// it sets).
uint32_t entityAvatarPinataCrateNetSyncHandleUnmarked(avatarInst_s* avatar, liveMsg_s* msg, uint32_t offset) {
  const CrateUnit unit = ReceiveCrateUnit(msg, offset);
  SetJuiceFlags(Juice(avatar), kJuicePacked, 0u);
  const uint32_t result = support::supportPinataMsg_Send_AvatarUnmarked(avatar);
  if (unit.owner == nullptr) {
    return result;
  }
  TakeCrateUnit(unit.owner, unit);
  entityAvatarPinataCrate_meTellCursorMarkers(unit.owner);
  return 0;
}
DETIP_NATIVE(sub_82329B28, entityAvatarPinataCrateNetSyncHandleUnmarked);

// entityAvatarPinataCrateNetSyncHandleRequestSendTo(crate, msg, offset): a client asked the host to send the crate to a
// player (its session key, the player's id and gamertag): the crate is sent (with flags 7) unless it holds wildcards
// or its contents are of tag 29 or 32, and whether it was goes to the session's members (message 219).
void entityAvatarPinataCrateNetSyncHandleRequestSendTo(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint32_t read = 0;
  uint64_t xuid = 0;
  char16_t gamertag[kCrateFromLength] = {};
  uint32_t sent = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  const uint32_t idOffset = native::net::netPackCommonCompressSessionKeyFrom(buffer, &key, kGameIdBits) + kGameIdBits;
  CompressFrom(XuidPack(), buffer, &xuid, 0u, idOffset);
  read = PackBits(XuidPack()) + idOffset;
  native::net::netPackCommonStringUnicodeFrom(gamertag, kCrateFromLength, buffer, &read);
  if (!(CrateOf(crate)->numWildcards > 0) && support::meGetCrateContentTag(crate) != kContentNoSendA && support::meGetCrateContentTag(crate) != kContentNoSendB) {
    sent = entityAvatarPinataCrateInstSend(crate, xuid, gamertag, kRequestSendFlags);
  }
  ReleaseDataBuffer(buffer);
  uint8_t* reply = GetDataBuffer(0u);
  PackGameId(reply, crate);
  read = sent != 0 ? 1u : 0u;
  CompressTo(BoolPack(), reply, &read, 0u, kGameIdBits);
  SendToSessionMembers(kMsgSendToResult, reply, FirstEntryBits(BoolPack()) + kGameIdBits);
  ReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_82329DB8, entityAvatarPinataCrateNetSyncHandleRequestSendTo);

// entityAvatarPinataCrateNetSyncSendStorageFlag(crate, flag) (name proposed: the crate's storage add and remove send it
// as its wildcards come and go): the crate's game id and a flag, sent to the session's members.
void entityAvatarPinataCrateNetSyncSendStorageFlag(avatarInst_s* crate, uint32_t flag) {
  uint32_t local = flag != 0 ? 1u : 0u;
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, crate);
  CompressTo(BoolPack(), buffer, &local, 0u, kGameIdBits);
  SendToSessionMembers(kMsgStorageFlag, buffer, FirstEntryBits(BoolPack()) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8232A818, entityAvatarPinataCrateNetSyncSendStorageFlag);

// entityAvatarPinataCrateNetSyncSendUnpack(crate) (name proposed: entityAvatarPinataCrateNetSyncHandleUnpack answers
// it): the crate's game id and the local user's session key (-1 when the user is not signed in), sent to the host.
void entityAvatarPinataCrateNetSyncSendUnpack(avatarInst_s* crate) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, crate);
  const uint32_t user = live::liveUiSystemGetUser();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupIsSignedIn(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0u);
  }
  int32_t local = static_cast<int32_t>(static_cast<int8_t>(key & 0xFFu));
  netPackInst_s* keyPack = platform::online::netPackGetCursorMemberPack();
  CompressTo(keyPack, buffer, &local, 0u, kGameIdBits);
  SendToHost(kMsgUnpack, buffer, FirstEntryBits(keyPack) + kGameIdBits, nullptr);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8232A9A0, entityAvatarPinataCrateNetSyncSendUnpack);

// _entityAvatarPinataCrateNetSyncGetCreateSize(inst): the bits of the crate's create message: its message and name,
// the players' label, the money, item and mode packs twice, the tag and the flags, and the create pack.
uint32_t _entityAvatarPinataCrateNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const entityAvatarPinataCrateInst_s* part = CrateOf(avatar_support::AsAvatar(inst));
  CratePacks& packs = Packs();
  const uint32_t message = native::net::netPackCommonStringUnicodeGetSize(part->message, kCrateMessageLength);
  const uint32_t name = native::net::netPackCommonStringUnicodeGetSize(part->from, kCrateFromLength);
  const uint32_t names = message + name;
  const uint32_t label = support::supportPinataLabelNetSyncGetSizePlayersLabel();
  const uint32_t twice = (PackBits(&packs.items) + PackBits(&packs.money) + PackBits(&packs.mode)) << 1;
  const uint32_t total = (names + label) + twice + PackBits(TagPack()) + PackBits(&packs.flags);
  return total + PackBits(&packs.create);
}
DETIP_NATIVE(sub_82328F28, _entityAvatarPinataCrateNetSyncGetCreateSize);

// _entityAvatarPinataCrateNetSyncGetCreateParamsSize(params): the create params' size (920 bytes on the guest).
uint32_t _entityAvatarPinataCrateNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(crateCreateParams_s));
}
DETIP_NATIVE(sub_82328FC0, _entityAvatarPinataCrateNetSyncGetCreateParamsSize);

// entityAvatarPinataCrateNetSyncSendMode(crate): the crate's game id and mode sent to the session's members.
void entityAvatarPinataCrateNetSyncSendMode(avatarInst_s* crate) {
  SendField(crate, entityAvatarPinataCrateGetModePack(), &CrateOf(crate)->mode, kMsgMode);
}
DETIP_NATIVE(sub_8232A030, entityAvatarPinataCrateNetSyncSendMode);

// entityAvatarPinataCrateNetSyncSendNumItems(crate) (name proposed): the crate's game id and units in use sent to the
// session's members.
void entityAvatarPinataCrateNetSyncSendNumItems(avatarInst_s* crate) {
  SendField(crate, entityAvatarPinataCrateGetItemsPack(), &CrateOf(crate)->storage.numOfObj, kMsgNumItems);
}
DETIP_NATIVE(sub_8232A378, entityAvatarPinataCrateNetSyncSendNumItems);

// entityAvatarPinataCrateNetSyncRequestSendTo(crate, xuid, gamertag): a client asks the host to send the crate to a
// player: the crate's game id, this box's session key, the player's id and gamertag (16 wide characters), sent to the
// running session's host box. Retail quirk: the original never sets r9 for meLiveSessionGroupSendToSingleBox, which
// gets the high half of g_liveSessions' address (0x82C50000) left there; natively null.
void entityAvatarPinataCrateNetSyncRequestSendTo(avatarInst_s* crate, uint64_t xuid, const char16_t* gamertag) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, crate);
  const uint32_t offset = native::net::netPackCommonCompressLocalSessionKeyTo(buffer, kGameIdBits) + kGameIdBits;
  CompressTo(XuidPack(), buffer, &xuid, 0u, offset);
  uint32_t local = PackBits(XuidPack()) + offset;
  native::net::netPackCommonStringUnicodeTo(gamertag, kCrateFromLength, buffer, &local);
  SendToHost(kMsgRequestSendTo, buffer, local, nullptr);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82329C88, entityAvatarPinataCrateNetSyncRequestSendTo);

// entityAvatarPinataCrateNetSyncSendMessage(crate): the crate's game id and its message (256 wide characters) sent to
// the session. Returns the send's result.
uint32_t entityAvatarPinataCrateNetSyncSendMessage(avatarInst_s* crate) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, crate);
  uint32_t offset = kGameIdBits;
  native::net::netPackCommonStringUnicodeTo(CrateOf(crate)->message, kCrateMessageLength, buffer, &offset);
  const uint32_t sent = SendToSession(kMsgMessage, buffer, offset);
  ReleaseDataBuffer(buffer);
  return sent;
}
DETIP_NATIVE(sub_8232A1A0, entityAvatarPinataCrateNetSyncSendMessage);

// entityAvatarPinataCrateNetSyncHandleMessage(crate, msg, offset): the crate takes the message it is sent; the host (or
// a box outside a running session) passes it on. Returns the copy's result, or the send's when it passes it on.
uint32_t entityAvatarPinataCrateNetSyncHandleMessage(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  char16_t text[kCrateMessageLength] = {};
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t read = kGameIdBits;
  native::net::netPackCommonStringUnicodeFrom(text, kCrateMessageLength, buffer, &read);
  uint32_t result = static_cast<uint32_t>(libcmt::wcsncpy_s(CrateOf(crate)->message, kCrateMessageLength, text, kCrateMessageLength - 1));
  if (!ClientOfRunningSession()) {
    result = entityAvatarPinataCrateNetSyncSendMessage(crate);
  }
  ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_8232A290, entityAvatarPinataCrateNetSyncHandleMessage);

// entityAvatarPinataCrateNetSyncHandleNumItems(crate, msg, offset): the crate's units in use sent to it, taken once for
// each of the two players' cursors that is not working with it. Retail quirk: the test is inverted (a cursor working
// with this very crate does not set it), and a missing cursor sets nothing for it. (The original returns what the last
// call leaves in r3, the cursor workspace; natively 0.)
uint32_t entityAvatarPinataCrateNetSyncHandleNumItems(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  uint32_t count = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  CompressFrom(entityAvatarPinataCrateGetItemsPack(), buffer, &count, 0u, kGameIdBits);
  if (crate != nullptr) {
    const uint32_t items = count;
    for (uint32_t player = 0; player < 2; ++player) {
      cursor::cursorMain_s* cursors = cursor::cursorMainGetWorkspace(garden::gardenMainGetGardenScene());
      cursor::cursorInst_s* cursor = cursor::cursorMainGetPlayerCursor(cursors, player);
      if (cursor != nullptr && cursor::cursorInstGetCrate(cursor) != crate) {
        CrateOf(crate)->storage.numOfObj = items;
      }
    }
  }
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_8232A4E8, entityAvatarPinataCrateNetSyncHandleNumItems);

// entityAvatarPinataCrateNetSyncSendMoneyLevel(crate, change): the crate's game id and money sent to the session: a
// client of a running session sends the change it made, the host the crate's cash. Returns the send's result.
uint32_t entityAvatarPinataCrateNetSyncSendMoneyLevel(avatarInst_s* crate, uint32_t change) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, crate);
  netPackInst_s* money = entityAvatarPinataCrateGetMoneyPack();
  const uint32_t* data = ClientOfRunningSession() ? &change : &CrateOf(crate)->cash;
  CompressTo(money, buffer, data, 0u, kGameIdBits);
  const uint32_t sent = SendToSession(kMsgMoneyLevel, buffer, PackBits(money) + kGameIdBits);
  ReleaseDataBuffer(buffer);
  return sent;
}
DETIP_NATIVE(sub_8232A5E8, entityAvatarPinataCrateNetSyncSendMoneyLevel);

// entityAvatarPinataCrateNetSyncHandleMoneyLevel(crate, msg, offset): the money sent to the crate: the host adds the
// change to its cash and sends the new level on; a client of a running session takes the level as its cash. Returns
// the send's result on the host, else 0 (what the original leaves in r3 is nothing it sets).
uint32_t entityAvatarPinataCrateNetSyncHandleMoneyLevel(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  uint32_t value = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  CompressFrom(entityAvatarPinataCrateGetMoneyPack(), buffer, &value, 0u, kGameIdBits);
  const uint32_t cash = ClientOfRunningSession() ? value : CrateOf(crate)->cash + value;
  entityAvatarPinataCrateInstSetCash(crate, cash);
  uint32_t result = 0;
  if (!ClientOfRunningSession()) {
    result = entityAvatarPinataCrateNetSyncSendMoneyLevel(crate, 0u);
  }
  ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_8232A6F8, entityAvatarPinataCrateNetSyncHandleMoneyLevel);

// The live messages the crate's handler unpacks inline (native only). Access denied (219): a flag, false plays the
// access denied sound. The mode (220): the crate goes to it. The wildcards flag (222): taken as the crate's wildcards.
// Each returns what the original leaves in r3: the flag read's bits (219, 222), 0 for the mode.
uint32_t entityAvatarPinataCrateNetSyncHandleAccessDenied([[maybe_unused]] avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  uint32_t value = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t result = native::net::netPackPinataCompressBoolFrom(buffer, &value, kGameIdBits);
  if (value == 0) {
    player::mePlayAccessDeniedSound();
    result = 0;
  }
  ReleaseDataBuffer(buffer);
  return result;
}

uint32_t entityAvatarPinataCrateNetSyncHandleMode(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  int32_t mode = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  CompressFrom(entityAvatarPinataCrateGetModePack(), buffer, &mode, 0u, kGameIdBits);
  _entityAvatarPinataCrateInstSetMode(crate, mode);
  ReleaseDataBuffer(buffer);
  return 0;
}

uint32_t entityAvatarPinataCrateNetSyncHandleWildcards(avatarInst_s* crate, liveMsg_s* msg, uint32_t offset) {
  uint32_t value = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  const uint32_t result = native::net::netPackPinataCompressBoolFrom(buffer, &value, kGameIdBits);
  CrateOf(crate)->numWildcards = static_cast<int32_t>(value);
  ReleaseDataBuffer(buffer);
  return result;
}

// The session key of entityAvatarPinataCrateNetSyncHandleUnpack (native only): unpacked after the game id.
uint8_t entityAvatarPinataCrateNetSyncReadUnpackKey(liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  native::net::netPackCommonCompressSessionKeyFrom(buffer, &key, kGameIdBits);
  ReleaseDataBuffer(buffer);
  return key;
}

}  // namespace detip::native::entity
