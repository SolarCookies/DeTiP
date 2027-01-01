#pragma once

// support_pinata_shop, native: what the shop and service files share (stage 1 support_pinata_shop_support.h): the
// service workspace (which player uses each service, the lists of the items bought there), the cursors of a scene, the
// live message steps their senders and handlers repeat, and the packs they pack with.

#include <cstdint>

#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_pending.h"
#include "game/support/support_pinata_shop_types.h"

namespace detip::native::support::pinata_shop {

// The channel every shop and service message goes on (IgnoreOld and AckRequired), the current session's key and the
// bits a game id and a session key take.
inline constexpr uint32_t kChannel = 6;
inline constexpr uint32_t kSessionKeyCurrent = 101;
inline constexpr uint32_t kGameIdBits = 21;

// The actor's own part of an actor, after the avatar's (actor_support.h's ActorOf, which brings in the actor's pending
// header).
inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* avatar) {
  static const uint32_t offset = [] {
    obj::objSizeInfo_s sizes{};
    avatar::avatar_meGetSize(&sizes);
    constexpr uint32_t align = static_cast<uint32_t>(alignof(actor::actorInst_s));
    return (sizes.instance + align - 1) & ~(align - 1);
  }();
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + offset);
}

// The workspace and its parts.
inline supportPinataServiceWorkspace_s* Workspace() {
  return supportPinataServiceGetWorkspace();
}

// A service's session key, signed.
inline int32_t SlotKey(uint32_t service) {
  return static_cast<int8_t>(Workspace()->slotKeys[service]);
}

// The shop a session key uses, kServiceCount when none (supportPinataService_meFindShop, inlined everywhere).
inline uint32_t ShopOfKey(int32_t key) {
  for (uint32_t service = 0; service < kShopCount; ++service) {
    if (SlotKey(service) == key) {
      return service;
    }
  }
  return kServiceCount;
}

inline ds::dsList2_s& List(uint32_t service) {
  return Workspace()->lists[service];
}

// The items of a shop's list.
inline supportPinataShopItem_s* ItemsBegin(const ds::dsList2_s& list) {
  return reinterpret_cast<supportPinataShopItem_s*>(list.base.get());
}

inline supportPinataShopItem_s* ItemsEnd(const ds::dsList2_s& list) {
  return reinterpret_cast<supportPinataShopItem_s*>(list.top.get());
}

// The items of a list in the original's count (the blocks from begin to top, rounded up).
inline uint32_t ItemCount(const ds::dsList2_s& list) {
  const uint8_t* begin = list.base.get();
  const uint8_t* top = list.top.get();
  return begin < top ? static_cast<uint32_t>(top - begin - 1) / static_cast<uint32_t>(sizeof(supportPinataShopItem_s)) + 1u : 0u;
}

// The shop's list emptied, as the original inlines it: its top back at its begin and no item marked.
inline void ResetServiceList(uint32_t service) {
  ds::dsList2_s& list = List(service);
  list.listSize = 0;
  list.top = list.base;
}

// The byte that says what a session key's player waits for.
inline uint8_t& KeyWaiting(uint8_t key) {
  return Workspace()->keyWaiting[static_cast<int8_t>(key)];
}

// The scene the first of the scene workspace's units in the active state names (its appSceneId_e 1), null for none.
inline app::appScene_s* ActiveScene() {
  for (uint32_t unit = 0; unit < 5; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == 1) {
      return app::appSceneWorkspaceGetUnitScene(unit);
    }
  }
  return nullptr;
}

// The cursors of a garden scene, null for no scene.
inline cursor::cursorMain_s* SceneCursors(app::appScene_s* scene) {
  return scene != nullptr ? scene::scenePinataGetCursorMain(scene->game) : nullptr;
}

// The local cursor of a garden scene's cursors (their +20), null without cursors.
inline cursor::cursorInst_s* LocalCursor(app::appScene_s* scene) {
  return scene != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
}

inline cursor::cursorInst_s* ActiveLocalCursor() {
  return LocalCursor(ActiveScene());
}

// The cursor of a session key in the active scene.
inline cursor::cursorInst_s* KeyCursor(uint8_t key) {
  return cursor::cursorMainGetCursor(SceneCursors(ActiveScene()), key);
}

// The session key byte of a cursor's player, as a signed word.
inline uint32_t CursorKeyWord(const cursor::cursorInst_s* cursor) {
  return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(cursor::cursorInstGetBox(cursor))));
}

using live::IsHosting;
using live::IsClient;

inline bool IsUserLocal(uint32_t key) {
  return live::liveSessionInstIsUserLocal(0, key) != 0;
}

// The local user's session key in the current session, 0xFFFFFFFF when the user has no group.
inline uint32_t LocalSessionKey() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) == 0) {
    return 0xFFFFFFFFu;
  }
  return live::liveUserGroupGetSessionKey(user, 0);
}

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

// The pack calls on a value at data.
inline void CompressTo(live::netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t bit) {
  net::netPackInstCompressTo(pack, buffer, data, index, bit);
}

inline void CompressFrom(live::netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t bit) {
  net::netPackInstCompressFrom(pack, buffer, data, index, bit);
}

inline uint32_t FirstEntryBits(const live::netPackInst_s* pack) {
  return net::netPackInstGetFirstEntryBits(pack);
}

inline uint32_t PackBits(const live::netPackInst_s* pack) {
  return net::netPackInstGetBits(pack);
}

// The live message unpacked from bit offset into the receive buffer, which is returned; its fixed data goes to data and
// the count of its extra bits to extraBits when they are given. (The message is its bytes, which game/live reads.)
inline uint8_t* Unpack(live::liveMsg_s* msg, uint32_t offset, uint8_t* data = nullptr, uint32_t* extraBits = nullptr) {
  uint8_t* buffer = GetDataBuffer(0);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(reinterpret_cast<const uint8_t*>(msg), data, buffer, extraBits, offset);
  return buffer;
}

// A session key packed at bit from the word at value; the bits a key takes; a key read into key.
inline void PackKey(uint8_t* buffer, const uint32_t* value, uint32_t bit) {
  CompressTo(net::netPackGetSessionKeyPack(), buffer, value, 0, bit);
}

inline uint32_t KeyPackBits() {
  return FirstEntryBits(net::netPackGetSessionKeyPack());
}

inline uint32_t UnpackKey(const uint8_t* buffer, uint8_t* key, uint32_t bit) {
  return net::netPackCommonCompressSessionKeyFrom(buffer, key, bit);
}

// A service packed at bit 0 from the word at value; the bits it takes.
inline uint32_t PackService(uint8_t* buffer, const uint32_t* value) {
  live::netPackInst_s* pack = net::netPackGetPinataServicePack();
  CompressTo(pack, buffer, value, 0, 0);
  return FirstEntryBits(pack);
}

// An object's game id packed and read.
inline uint32_t AvatarTo(uint8_t* buffer, const avatar::avatarInst_s* avatar, uint32_t bit, uint32_t check = 1) {
  return net::netPackCommonAvatarTo(buffer, &reinterpret_cast<const obj::objInst_s*>(avatar)->_id.complete, bit, check);
}

inline uint32_t AvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit) {
  return net::netPackCommonAvatarFrom(buffer, id, bit, 1);
}

inline avatar::avatarInst_s* FindOwner(const obj::gameIdComplete_s* id) {
  return game::gameIdFindOwner(id, 1, 1);
}

// The live session states that take messages.
inline bool SessionSends(const live::liveSessionInst_s* session) {
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

// The message sent to the running session's host box alone, its fixed data at data when it has any.
inline void SendToHost(uint32_t msgId, const uint8_t* buffer, uint32_t bits, const void* data = nullptr, uint32_t channel = kChannel) {
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(kSessionKeyCurrent);
  if (session == nullptr || !SessionSends(session)) {
    return;
  }
  live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, msgId, channel, data, buffer, bits, 0);
}

// One member's send: the message to its address when it is connected.
inline void SendToMemberAt(live::liveSessionInst_s* session, uint8_t key, uint32_t msgId, const uint8_t* buffer, uint32_t bits) {
  if (live::liveSessionInstIsMemberConnected(session, key) == 0) {
    return;
  }
  void* address = live::liveSessionGroupGetAddress(live::liveSessionInstGetMembers(session), key);
  if (address == nullptr) {
    return;
  }
  live::liveMsgsOutboxSendEx(0, kSessionKeyCurrent, 1, msgId, kChannel, nullptr, buffer, bits, address, 0, 1, 0, 0);
}

// The message sent to each connected member of the running session.
inline void SendToMembers(uint32_t msgId, const uint8_t* buffer, uint32_t bits) {
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(kSessionKeyCurrent);
  if (session == nullptr || !SessionSends(session)) {
    return;
  }
  const int32_t count = live::liveSessionInstGetMemberCount(session);
  for (int32_t index = 0; index < count; ++index) {
    SendToMemberAt(session, live::liveSessionInstGetMemberKey(session, index), msgId, buffer, bits);
  }
}

// The message sent to the member of session key key alone (-1 for none).
inline void SendToMember(uint8_t key, uint32_t msgId, const uint8_t* buffer, uint32_t bits) {
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(kSessionKeyCurrent);
  if (session == nullptr || !SessionSends(session) || static_cast<int8_t>(key) == -1) {
    return;
  }
  SendToMemberAt(session, key, msgId, buffer, bits);
}

// A message's words after its id, as the shop and service messages carry them.
struct ShopMsgWords_s {
  obj::objMsg_s head;
  uint32_t arg[9];
};

// A message about one avatar (+4), with one word after it (+8).
struct ShopMsgAvatar_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t value;
};

using obj::SendMsg;
using avatar::SendMsg;

template <typename Msg>
inline void MsgInit(Msg* msg, uint32_t id) {
  obj::objMsgInit(reinterpret_cast<obj::objMsg_s*>(msg), id);
}

// The room a message is built in: past any message the table sizes, so objMsgInit's clear stays inside.
struct ShopMsgStorage {
  alignas(16) uint8_t bytes[256];
};

// A message of type Msg (an objMsg_s head and its own fields) built in storage with objMsgInit.
template <typename Msg>
inline Msg* NewShopMsg(ShopMsgStorage& storage, uint32_t id) {
  Msg* msg = reinterpret_cast<Msg*>(storage.bytes);
  obj::objMsgInit(&msg->head, id);
  return msg;
}

}  // namespace detip::native::support::pinata_shop
