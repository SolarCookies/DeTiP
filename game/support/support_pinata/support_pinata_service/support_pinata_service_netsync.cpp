// support_pinata_service_netsync, native: the shop services over the network. The host keeps who uses each service: a
// client asks it for a service (366, answered by 367) or through a shortcut (370, answered by 371), tells it when it is
// done (368), and the host sends the list of users (365) and sends a client out of a service (369). The mail crate has
// a user of its own (372 asks, 373 answers, 374 frees it). Local only for now: platform::online reports no session, so
// nothing is sent or received, but the packing and the handlers are the original's.

#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_shop_support.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

constexpr uint32_t kMsgListUpdate = 365;
constexpr uint32_t kMsgUseRequest = 366;
constexpr uint32_t kMsgUseReply = 367;
constexpr uint32_t kMsgUseDone = 368;
constexpr uint32_t kMsgKickUser = 369;
constexpr uint32_t kMsgShortcutRequest = 370;
constexpr uint32_t kMsgShortcutReply = 371;
constexpr uint32_t kMsgCrateRequest = 372;
constexpr uint32_t kMsgCrateReply = 373;
constexpr uint32_t kMsgCrateFree = 374;

constexpr uint32_t kMsgStarMenuRefresh = 665;
constexpr uint32_t kMsgServiceAnswer = 666;

// The session key byte of nobody.
constexpr uint8_t kKeyNobodyByte = 254;

// The traps a trap garden's reply carries, and the signposts into the trap gardens of services 10 and 11.
constexpr uint32_t kTrapCount = 12;
constexpr uint32_t kSignpostTrapFirst = 0;
constexpr uint32_t kSignpostTrapLast = 1;

// The service in use event: the table and its line, and the format the user's gamer tag is printed with.
constexpr uint32_t kEventTable = 383;
constexpr uint32_t kEventServiceInUse = 97;
constexpr char16_t kTagFormat[] = u"%s";  // 0x8212D438
constexpr uint32_t kTextBufferSize = 2048;
constexpr uint64_t kNone64 = 0xFFFFFFFFFFFFFFFFull;

// The message ids the handler reads keep their low 16 bits.
constexpr uint32_t kMsgIdMask = 0xFFFF;

// The ui message about a service: the star menu refreshed (665, whether the host asks it) or the host's answer to a
// request (666, granted).
struct ServiceUiMsg_s {
  obj::objMsg_s head;
  uint32_t value;
};

void SendUiMsg(uint32_t id, uint32_t value) {
  ServiceUiMsg_s msg{};
  obj::objMsgInit(&msg.head, id);
  msg.value = value;
  ui::uiSystemMessageHandler(&msg);
}

// A player of the session who has a game (its stage is set).
bool HasGame(const player::playerInst_s* player) {
  return player != nullptr && player::playerInstGetStage(player) != 0;
}

// The session key byte of a service (or of the mail crate's user, the slot after the services').
uint8_t& SlotKeyByte(uint32_t service) {
  return Workspace()->slotKeys[service];
}

// The marker of the active scene's local cursor. Retail quirk: without a local cursor the original reads the marker
// from guest address 224; natively the marker is null.
cursor::cursorMarker_s* LocalMarker() {
  cursor::cursorInst_s* const cursor = ActiveLocalCursor();
  return cursor != nullptr ? cursor::cursorInstGetMarker(cursor) : nullptr;
}

}  // namespace

// supportPinataServiceNetSyncSendListUpdate(service): the host sends each member who uses a service.
void supportPinataServiceNetSyncSendListUpdate(uint32_t service) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t value = service;
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressTo(servicePack, buffer, &value, 0, 0);
  const uint32_t key = static_cast<uint32_t>(SlotKey(service));
  const uint32_t serviceBits = FirstEntryBits(servicePack);
  live::netPackInst_s* const keyPack = net::netPackGetPinataServiceKeyPack();
  CompressTo(keyPack, buffer, &key, 0, serviceBits);
  const uint32_t bits = FirstEntryBits(keyPack) + serviceBits;
  SendToMembers(kMsgListUpdate, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594490, supportPinataServiceNetSyncSendListUpdate);

// meHandleListUpdate(msg, bit): a service's user from the host, then the star menu refreshed.
void meHandleListUpdate(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  uint32_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  CompressFrom(net::netPackGetPinataServiceKeyPack(), buffer, &key, 0, FirstEntryBits(servicePack));
  supportPinataServiceSetServiceInUse(1, service, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key))));
  SendUiMsg(kMsgStarMenuRefresh, 0);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594628, meHandleListUpdate);

// supportPinataServiceNetSyncRequestUseService(service): a client asks the host for a service.
void supportPinataServiceNetSyncRequestUseService(uint32_t service) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t value = service;
  const uint32_t serviceBits = PackService(buffer, &value);
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, serviceBits) + serviceBits;
  SendToHost(kMsgUseRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594718, supportPinataServiceNetSyncRequestUseService);

// supportPinataServiceNetSync_meHandleUseRequest(msg, bit): the host gives a free service to the asking player when it
// has a game, and answers.
void supportPinataServiceNetSync_meHandleUseRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  UnpackKey(buffer, &key, FirstEntryBits(servicePack));
  ReleaseDataBuffer(buffer);
  player::playerInst_s* const player = player::playerInstGetFromKey(key);
  if (SlotKeyByte(service) == kKeyNobodyByte && HasGame(player)) {
    supportPinataServiceSetServiceInUse(1, service, key);
    supportPinataServiceNetSync_meSendUseReply(key, service, 1);
    return;
  }
  supportPinataServiceNetSync_meSendUseReply(key, service, 0);
}
DETIP_NATIVE(sub_82594830, supportPinataServiceNetSync_meHandleUseRequest);

// supportPinataServiceNetSync_meSendUseReply(key, service, granted): the host's answer to a request for a service; a
// granted trap garden carries the trap list.
void supportPinataServiceNetSync_meSendUseReply(uint32_t key, uint32_t service, uint32_t granted) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = service;
  const uint32_t serviceBits = PackService(buffer, &value);
  value = granted != 0 ? 1u : 0u;
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &value, 0, serviceBits);
  uint32_t bits = FirstEntryBits(boolPack) + serviceBits;
  if (granted != 0 && (service == kServiceTrapFirst || service == kServiceTrapLast)) {
    traps::trapsManagerNetPackTraps(buffer, &bits, traps::trapsManagerGetWorkspace());
  }
  SendToMember(static_cast<uint8_t>(key), kMsgUseReply, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594950, supportPinataServiceNetSync_meSendUseReply);

// supportPinataServiceNetSync_meHandleUseReply(msg, bit): the host's answer: a shop answers the star menu, a trap garden
// takes the trap list and switches to its garden, or shows who is in it; the local marker stops waiting.
void supportPinataServiceNetSync_meHandleUseReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  uint32_t granted = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  const uint32_t serviceBits = FirstEntryBits(servicePack);
  uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &granted, serviceBits) + serviceBits;
  if (service != kServiceTrapFirst && service != kServiceTrapLast) {
    SendUiMsg(kMsgServiceAnswer, granted);
    ReleaseDataBuffer(buffer);
    return;
  }
  if (granted != 0) {
    traps::trapsManagerNetUnpackTraps(buffer, &bits, kTrapCount);
    entity::entityAvatarPinataSignpost_meSwitchGardenScene(entity::entityAvatarPinataSignpostGetSlot(service == kServiceTrapFirst ? kSignpostTrapFirst : kSignpostTrapLast));
  } else {
    supportPinataServiceNetSync_meShowServiceInUse(service);
  }
  cursor::cursorMarkerSetWaitingForLiveReply(LocalMarker(), 0, 0);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594B00, supportPinataServiceNetSync_meHandleUseReply);

// supportPinataServiceNetSyncSendServiceUseDone(key, user, service): a client tells the host its player of key left a
// service.
void supportPinataServiceNetSyncSendServiceUseDone(uint32_t key, uint32_t user, uint32_t service) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = user;
  live::netPackInst_s* const userPack = net::netPackPinataGetValuePack();
  CompressTo(userPack, buffer, &value, 0, 0);
  value = service;
  const uint32_t userBits = PackBits(userPack);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressTo(servicePack, buffer, &value, 0, userBits);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  const uint32_t keyBit = FirstEntryBits(servicePack) + userBits;
  PackKey(buffer, &value, keyBit);
  SendToHost(kMsgUseDone, buffer, KeyPackBits() + keyBit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594CA0, supportPinataServiceNetSyncSendServiceUseDone);

// meHandleServiceUseDone(msg, bit): the host lets a player leave the service it uses.
void meHandleServiceUseDone(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t user = 0;
  uint32_t service = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const userPack = net::netPackPinataGetValuePack();
  CompressFrom(userPack, buffer, &user, 0, 0);
  const uint32_t userBits = PackBits(userPack);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, userBits);
  UnpackKey(buffer, &key, FirstEntryBits(servicePack) + userBits);
  ReleaseDataBuffer(buffer);
  if (SlotKey(service) == static_cast<int8_t>(key)) {
    supportPinataServiceLeavingShop(service, key, user);
  }
}
DETIP_NATIVE(sub_82594DE8, meHandleServiceUseDone);

// supportPinataServiceNetSync_meSendKickUser(key, service): the host sends the player of key out of a service.
void supportPinataServiceNetSync_meSendKickUser(uint32_t key, uint32_t service) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = service;
  const uint32_t serviceBits = PackService(buffer, &value);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  PackKey(buffer, &value, serviceBits);
  SendToMember(static_cast<uint8_t>(key), kMsgKickUser, buffer, KeyPackBits() + serviceBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82594EE8, supportPinataServiceNetSync_meSendKickUser);

// supportPinataServiceNetSyncHandleKickUser(msg, bit): the host sent this box's player out of a shop, or out of a trap
// garden (the journal closes first); the garden is refreshed.
void supportPinataServiceNetSyncHandleKickUser(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  UnpackKey(buffer, &key, FirstEntryBits(servicePack));
  ReleaseDataBuffer(buffer);
  if (static_cast<int32_t>(service) < static_cast<int32_t>(kShopCount)) {
    supportPinataServiceClientHandleBeingKickedFromShop(service, key);
  } else {
    ui::JournalBorder__CloseOpenJournal();
    supportPinataService_meLeaveService(service, 0, 0xFFFFFFFFu);
  }
  *app::appSceneWorkspaceGetRefreshFlag() = 1;
  *app::appSceneWorkspaceGetMenuFlag() = 0;
}
DETIP_NATIVE(sub_82595060, supportPinataServiceNetSyncHandleKickUser);

// supportPinataServiceNetSyncSendShortcutRequest(cursor, service): a client asks the host for a service through a
// shortcut, for its cursor's player. Retail quirk: the message goes out of a receive buffer.
void supportPinataServiceNetSyncSendShortcutRequest(cursor::cursorInst_s* cursor, uint32_t service) {
  uint8_t* const buffer = GetDataBuffer(0);
  uint32_t value = service;
  const uint32_t serviceBits = PackService(buffer, &value);
  value = CursorKeyWord(cursor);
  PackKey(buffer, &value, serviceBits);
  SendToHost(kMsgShortcutRequest, buffer, KeyPackBits() + serviceBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82595160, supportPinataServiceNetSyncSendShortcutRequest);

// meHandleUseRequest(msg, bit): the host answers a shortcut request: a service nobody uses (its key negative) goes to
// the asking player.
void meHandleUseRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressFrom(servicePack, buffer, &service, 0, 0);
  UnpackKey(buffer, &key, FirstEntryBits(servicePack));
  ReleaseDataBuffer(buffer);
  if (SlotKeyByte(service) < 128) {
    meSendServiceUseReply(key, 0);
    return;
  }
  supportPinataServiceSetServiceInUse(1, service, key);
  meSendServiceUseReply(key, 1);
}
DETIP_NATIVE(sub_82595288, meHandleUseRequest);

// meSendServiceUseReply(key, granted): the host's answer to a shortcut request. Retail quirk: it goes out of a receive
// buffer.
void meSendServiceUseReply(uint32_t key, uint32_t granted) {
  uint8_t* const buffer = GetDataBuffer(0);
  uint32_t value = granted != 0 ? 1u : 0u;
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &value, 0, 0);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  const uint32_t boolBits = FirstEntryBits(boolPack);
  PackKey(buffer, &value, boolBits);
  SendToMember(static_cast<uint8_t>(key), kMsgShortcutReply, buffer, KeyPackBits() + boolBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82595380, meSendServiceUseReply);

// meHandleUseReply(msg, bit): the host's answer to a shortcut request, handed to the marker of the player's cursor.
void meHandleUseReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t granted = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t boolBits = net::netPackPinataCompressBoolFrom(buffer, &granted, 0);
  UnpackKey(buffer, &key, boolBits);
  ReleaseDataBuffer(buffer);
  if (cursor::cursorInst_s* const cursor = KeyCursor(key); cursor != nullptr) {
    cursor::cursorMarkerHandleProcessingReply(cursor::cursorInstGetMarker(cursor), granted);
  }
}
DETIP_NATIVE(sub_82595500, meHandleUseReply);

// supportPinataServiceNetSync_meRequestCrate(): a client asks the host for the mail crate; the local marker waits.
void supportPinataServiceNetSync_meRequestCrate() {
  SendToHost(kMsgCrateRequest, nullptr, 0);
  cursor::cursorMarkerSetWaitingForLiveReply(LocalMarker(), 1, 0);
}
DETIP_NATIVE(sub_82595600, supportPinataServiceNetSync_meRequestCrate);

// meHandleShortcutRequest(msg, bit, key): the host gives the mail crate to the asking player when nobody has it, and
// answers. Retail quirk: the answer goes out of a receive buffer.
void meHandleShortcutRequest([[maybe_unused]] live::liveMsg_s* msg, [[maybe_unused]] uint32_t bit, uint32_t key) {
  uint32_t granted = 0;
  if (SlotKeyByte(kServiceCrateUser) == kKeyNobodyByte) {
    granted = 1;
    SlotKeyByte(kServiceCrateUser) = static_cast<uint8_t>(key);
  }
  uint8_t* const buffer = GetDataBuffer(0);
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &granted, 0, 0);
  SendToMember(static_cast<uint8_t>(key), kMsgCrateReply, buffer, FirstEntryBits(boolPack));
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825956E0, meHandleShortcutRequest);

// meHandleShortcutReply(msg, bit): the host's answer about the mail crate: the local marker stops waiting and the mail
// alert takes the answer.
void meHandleShortcutReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t granted = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  net::netPackPinataCompressBoolFrom(buffer, &granted, 0);
  ReleaseDataBuffer(buffer);
  cursor::cursorInst_s* const cursor = ActiveLocalCursor();
  if (cursor == nullptr) {
    return;
  }
  cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(cursor), 0, 0);
  ui::IngameAlertMail_meCrateTakenCallback(granted);
}
DETIP_NATIVE(sub_82595848, meHandleShortcutReply);

// meServiceNetSyncMsgHandler(user, msg, bit): the service messages (365 to 374) handed to their handlers. Returns 0.
uint32_t meServiceNetSyncMsgHandler(const void* user, live::liveMsg_s* msg, uint32_t bit) {
  uint32_t id = 0;
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, &id, 0, bit);
  id &= kMsgIdMask;
  if (user == nullptr) {
    return 0;
  }
  const uint8_t key = live::liveUserGetSessionKey(user);
  switch (id) {
    case kMsgListUpdate:
      meHandleListUpdate(msg, bit);
      break;
    case kMsgUseRequest:
      supportPinataServiceNetSync_meHandleUseRequest(msg, bit);
      break;
    case kMsgUseReply:
      supportPinataServiceNetSync_meHandleUseReply(msg, bit);
      break;
    case kMsgUseDone:
      meHandleServiceUseDone(msg, bit);
      break;
    case kMsgKickUser:
      supportPinataServiceNetSyncHandleKickUser(msg, bit);
      break;
    case kMsgShortcutRequest:
      meHandleUseRequest(msg, bit);
      break;
    case kMsgShortcutReply:
      meHandleUseReply(msg, bit);
      break;
    case kMsgCrateRequest:
      meHandleShortcutRequest(msg, bit, key);
      break;
    case kMsgCrateReply:
      meHandleShortcutReply(msg, bit);
      break;
    case kMsgCrateFree:
      SlotKeyByte(kServiceCrateUser) = static_cast<uint8_t>(kServiceKeyNobody);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_82595948, meServiceNetSyncMsgHandler);

// supportPinataServiceNetSyncUserLeft(key): a player left the session: its shop's items are rolled back (or its
// callouts unmarked at the doctor and the tinker), it leaves its shop and trap garden, and it lets the mail crate go.
void supportPinataServiceNetSyncUserLeft(uint32_t key) {
  const int32_t player = static_cast<int8_t>(key);
  const uint32_t shop = ShopOfKey(player);
  uint32_t trap = kServiceCount;
  for (uint32_t service = kServiceTrapFirst; service < kServiceCount; ++service) {
    if (SlotKey(service) == player) {
      trap = service;
      break;
    }
  }
  switch (shop) {
    case 0:
    case 1:
    case 4:
    case 5:
    case 8:
      supportPinataShopNetSyncRollbackForUser(key);
      break;
    case kServiceDoctor:
    case kServiceTinker:
      supportPinataShopUnmarkAllCallout(key, shop);
      break;
    default:
      break;
  }
  supportPinataServiceLeavingShop(shop, key, 0);
  supportPinataServiceLeavingShop(trap, key, 0);
  if (static_cast<int8_t>(SlotKeyByte(kServiceCrateUser)) == player) {
    SlotKeyByte(kServiceCrateUser) = static_cast<uint8_t>(kServiceKeyNobody);
  }
}
DETIP_NATIVE(sub_82595AD8, supportPinataServiceNetSyncUserLeft);

// supportPinataServiceNetSync_meShowServiceInUse(service): the trap garden's user, by gamer tag, told to the local
// player as the service in use event.
void supportPinataServiceNetSync_meShowServiceInUse(uint32_t service) {
  const uint8_t key = SlotKeyByte(service);
  if (key == kKeyNobodyByte) {
    return;
  }
  ui::uiLocTextArgList_s* const list = ui::uiLocTextArgListInit();
  const char16_t* const tag = live::liveSessionGroupUserGetTag(0, key);
  char16_t* const text = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(text, kTextBufferSize, kTagFormat, tag);
  const int32_t length = xapi::lstrlenW(text);
  ui::uiLocTextArgListAddTextArg(list, text, static_cast<uint32_t>(length) + 1);
  game::gameEventSendCharacterFromTableEx(kEventTable, kEventServiceInUse, kNone64, nullptr, nullptr, 0, nullptr, nullptr, list, 0, 0, 0, 0, kNone64, 0, kNone64);
  ui::uiLocTextArgListRelease(list);
}
DETIP_NATIVE(sub_82595BE8, supportPinataServiceNetSync_meShowServiceInUse);

}  // namespace detip::native::support
