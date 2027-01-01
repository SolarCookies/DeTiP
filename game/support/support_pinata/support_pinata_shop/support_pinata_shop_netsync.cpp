// support_pinata_shop_netsync, native: the shops over the network (messages 331 to 362). A client's player shops on the
// host: every buy, placement, sale, mark and callout is asked of the host, which applies it to its lists and the
// garden and answers the asking box alone. While a request is out the player's byte of the waiting table says what to
// roll back should the player leave (0 a purchase, 1 a sale). Local only for now: platform::online reports no session,
// so nothing is sent or received, but the packing and the handlers are the original's.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_message_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_pinata_shop_support.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "ml/ml_constants.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

constexpr uint32_t kMsgPlaceRequest = 331;
constexpr uint32_t kMsgPlaceReply = 332;
constexpr uint32_t kMsgMarkForCalloutRequest = 333;
constexpr uint32_t kMsgMarkForCalloutReply = 334;
constexpr uint32_t kMsgUnmarkForCalloutRequest = 335;
constexpr uint32_t kMsgUnmarkAllCallout = 336;
constexpr uint32_t kMsgPlaceUndo = 337;
constexpr uint32_t kMsgBuyCancel = 338;
constexpr uint32_t kMsgBuy = 339;
constexpr uint32_t kMsgSellRequest = 340;
constexpr uint32_t kMsgSellReply = 341;
constexpr uint32_t kMsgSellUndo = 342;
constexpr uint32_t kMsgSellDelete = 343;
constexpr uint32_t kMsgSellCancel = 344;
constexpr uint32_t kMsgSell = 345;
constexpr uint32_t kMsgBuyAccessoryRequest = 346;
constexpr uint32_t kMsgBuyAccessoryReply = 347;
constexpr uint32_t kMsgSellAccessoryRequest = 348;
constexpr uint32_t kMsgSellAccessoryReply = 349;
constexpr uint32_t kMsgSwapAccessoryRequest = 350;
constexpr uint32_t kMsgSwapAccessoryReply = 351;
constexpr uint32_t kMsgHunterLeft = 352;
constexpr uint32_t kMsgPlaceCarriedRequest = 353;
constexpr uint32_t kMsgPlaceCarriedReply = 354;
constexpr uint32_t kMsgMustRemoveItem = 355;
constexpr uint32_t kMsgSetMarkedForSale = 356;
constexpr uint32_t kMsgRequestUnmark = 357;
constexpr uint32_t kMsgQuote = 358;
constexpr uint32_t kMsgQuoteReply = 359;
constexpr uint32_t kMsgBoughtTotemPiece = 360;
constexpr uint32_t kMsgTotemPiece = 361;
constexpr uint32_t kMsgRemoveCalloutItem = 362;
constexpr uint32_t kFirstShopMsg = 331;
constexpr uint32_t kLastShopIndex = 31;

constexpr uint32_t kMsgCheckoutDone = 661;
constexpr uint32_t kMsgPlayerStat = 647;

// The message ids the handler reads keep their low 16 bits.
constexpr uint32_t kMsgIdMask = 0xFFFF;

constexpr uint8_t kWaitingBuy = 0;
constexpr uint8_t kWaitingSell = 1;

// The marker's mode while selling.
constexpr int32_t kModeSell = 10;

// The tag classes the placements treat apart.
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassHome = 9;
constexpr int32_t kClassHouseBlock = 19;
constexpr int32_t kClassSeed = 28;

constexpr uint32_t kAbilityBought = 104;
constexpr uint32_t kSpeechGardenFull = 10;
constexpr uint32_t kSpeechInnFull = 41;
constexpr uint32_t kPropertiesUnmark = 240;
constexpr uint32_t kResidentByPlacement = 7;

// The checkout buttons the marker updates: after a sale is marked (11) and after a purchase is placed (10), and the
// markup actions of a sale (111, 11).
constexpr uint32_t kCheckoutSell = 11;
constexpr uint32_t kCheckoutBuy = 10;
constexpr uint32_t kMarkupAction = 111;
constexpr uint32_t kMarkupMode = 11;

// The hunter's player when nobody sent him.
constexpr uint8_t kKeyNobodyByte = 254;

// The rotation angles wrap into 0 to 2 pi.
constexpr float kAngleZero = 0.0f;              // 0x8215C724
constexpr float kFullVolume = 1.0f;             // 0x8215C734

// The coins sound a sale plays, named in a cue name buffer of 128 bytes.
constexpr char kCoinsCue[] = "XACT_CUE_COINS_COINS";  // 0x8212B514
constexpr uint32_t kCueNameSize = 128;

// The checkout's ui message (661), with no fields of its own.
struct CheckoutDoneMsg_s {
  obj::objMsg_s head;
};

// A player stat set (647): the stat (+4) and its value (+8).
struct PlayerStatMsg_s {
  obj::objMsg_s head;
  uint32_t stat;
  uint32_t value;
};

// The ui told the checkout is done.
void SendCheckoutDone() {
  ShopMsgStorage storage;
  CheckoutDoneMsg_s* const msg = NewShopMsg<CheckoutDoneMsg_s>(storage, kMsgCheckoutDone);
  ui::uiSystemMessageHandler(msg);
}

// A cursor's marker. Retail quirk: without a cursor the original reads the marker from guest address 224; natively it
// is null.
cursor::cursorMarker_s* MarkerOf(const cursor::cursorInst_s* cursor) {
  return cursor != nullptr ? cursor::cursorInstGetMarker(cursor) : nullptr;
}

// A marker's shop display box, as the box's own functions and the support module's text setters see it.
ui::uiShopDisplayBox_s* ShopBox(const cursor::cursorMarker_s* marker) {
  return reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get());
}

// A cursor's session key, signed. Retail quirk: without a cursor the original reads the key from guest address 172;
// natively it reads as 0.
int32_t CursorKey(const cursor::cursorInst_s* cursor) {
  return cursor != nullptr ? static_cast<int8_t>(cursor::cursorInstGetBox(cursor)) : 0;
}

// The session key of a marker's cursor, signed (0 without a marker, as CursorKey).
int32_t MarkerKey(const cursor::cursorMarker_s* marker) {
  return marker != nullptr ? CursorKey(cursor::cursorMarkerGetCursor(marker)) : 0;
}

void SendAck(cursor::cursorInst_s* cursor) {
  cursor::cursorMarkerNetSyncSendAck(cursor);
}

void StopWaiting(cursor::cursorMarker_s* marker) {
  cursor::cursorMarkerSetWaitingForLiveReply(marker, 0, 0);
}

// A cursor's session key packed at bit 0; the bits it takes.
uint32_t PackCursorKey(uint8_t* buffer, const cursor::cursorInst_s* cursor) {
  const uint32_t value = CursorKeyWord(cursor);
  PackKey(buffer, &value, 0);
  return KeyPackBits();
}

// A session key packed at bit from its byte.
void PackKeyByte(uint8_t* buffer, uint32_t key, uint32_t bit) {
  const uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  PackKey(buffer, &value, bit);
}

// A flag packed or read at bit through the pinata bool pack; the bits it takes.
uint32_t PackFlag(uint8_t* buffer, uint32_t value, uint32_t bit) {
  const uint32_t flag = value != 0 ? 1u : 0u;
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &flag, 0, bit);
  return FirstEntryBits(boolPack);
}

// The avatar a marker's active token carries, null for none. Retail quirk: a marker with no token reads the juice from
// guest address 120; natively there is none.
avatar::avatarInst_s* CarriedAvatar(cursor::cursorMarker_s* marker) {
  if (marker == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* const token = cursor::cursorMarkerGetActiveToken(marker);
  pinatajuice::pinatajuiceInst_s* const juice = token != nullptr ? avatar::avatarInstGetJuice(token) : nullptr;
  if (juice == nullptr) {
    return nullptr;
  }
  return pinatajuice::pinatajuiceGetPickingUp(juice);
}

// The yaw of an avatar wrapped into 0 to 2 pi.
float WrappedYaw(const avatar::avatarInst_s* avatar) {
  ml::mlRot_s rot{};
  avatar::avatarRotGetPYR(avatar, &rot);
  float yaw = rot.y;
  while (yaw < kAngleZero) {
    yaw += ml::kTwoPi;
  }
  while (yaw > ml::kTwoPi) {
    yaw -= ml::kTwoPi;
  }
  return yaw;
}

bool IsTagClass(const avatar::avatarInst_s* avatar, int32_t tagClass) {
  return static_cast<int32_t>(avatar->_pinata.tagClass) == tagClass;
}

}  // namespace

// supportPinataShopNetSyncRequestPlacement(cursor, plantAfterBuy, seedHole): a client asks the host to place the item
// its marker carries: the cursor's key, the carried item's yaw, its position, and for a seed whether to plant it and the
// seed hole it goes in.
void supportPinataShopNetSyncRequestPlacement(cursor::cursorInst_s* cursor, uint32_t plantAfterBuy, avatar::avatarInst_s* seedHole) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  avatar::avatarInst_s* const avatar = CarriedAvatar(MarkerOf(LocalCursor(cursor::cursorInstGetScene(cursor))));
  const float yaw = WrappedYaw(avatar);
  live::netPackInst_s* const anglePack = net::netPackGetShopAnglePack();
  CompressTo(anglePack, buffer, &yaw, 0, keyBits);
  uint32_t bits = PackBits(anglePack) + keyBits;
  bits += ml::mlNetPosXZCompressTo(buffer, &avatar->position, bits, cursor::cursorInstGetScene(cursor), 1);
  if (IsTagClass(avatar, kClassSeed)) {
    bits += net::netPackPinataCompressBoolTo(buffer, plantAfterBuy, bits);
    bits = net::netPackPinataCompressBoolTo(buffer, seedHole != nullptr ? 1u : 0u, bits) + bits;
    if (seedHole != nullptr) {
      AvatarTo(buffer, seedHole, bits);
      bits += kGameIdBits;
    }
  }
  SendToHost(kMsgPlaceRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82598078, supportPinataShopNetSyncRequestPlacement);

// meHandlePlaceRequest(msg, bit): the host places a client's carried item where it asked, if the garden has room (a
// house block needs its house, a home needs room in the homes), and answers.
void meHandlePlaceRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t plantAfterBuy = 0;
  float angle = kAngleZero;
  uint32_t extraBits = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit, nullptr, &extraBits);
  const uint32_t keyBits = UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  KeyWaiting(key) = 0;
  if (cursor == nullptr) {
    ReleaseDataBuffer(buffer);
    return;
  }
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop == kServiceCount) {
    SendAck(cursor);
    ReleaseDataBuffer(buffer);
    return;
  }
  live::netPackInst_s* const anglePack = net::netPackGetShopAnglePack();
  CompressFrom(anglePack, buffer, &angle, 0, keyBits);
  uint32_t bits = PackBits(anglePack) + keyBits;
  ml::mlVec pos{};
  bits += ml::mlNetPosXZCompressFrom(buffer, &pos, bits, cursor::cursorInstGetScene(cursor), 1);
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  avatar::avatarInst_s* inst = nullptr;
  uint32_t available = 1;
  avatar::avatarInst_s* seedHole = nullptr;
  avatar::avatarInst_s* const avatar = marker != nullptr ? cursor::cursorMarkerGetPickedUp(marker) : nullptr;
  if (avatar != nullptr && avatar->scene != nullptr) {
    ml::mlVec current{};
    avatar::avatarPosGet(avatar, &current);
    pos.y = current.y;
    avatar::avatarPosSet(avatar, &pos);
    ml::mlRot_s rot{};
    avatar::avatarRotGetPYR(avatar, &rot);
    rot.y = angle;
    avatar::avatarRotSetPYR(avatar, &rot);
    avatar::avatarMtxBuild(avatar);
    if (IsTagClass(avatar, kClassHouseBlock)) {
      const avatar::avatarInst_s* const house = entity::HouseBlockOf(avatar)->dummyHouse.get();
      if (house == nullptr || house->scene == nullptr) {
        supportPinataShopNetSyncSendPlacementReply(0, 1, nullptr, key);
        ReleaseDataBuffer(buffer);
        return;
      }
    }
    available = static_cast<uint32_t>(garden::gardenBudgetGetIsTagAvailable(avatar->_pinata.tag, static_cast<int32_t>(avatar->_pinata.tagClass)));
    bool place = true;
    if (IsTagClass(avatar, kClassHome)) {
      const int32_t helper = supportPinataContractGetHelperForContract(avatar->_pinata.tag);
      const uint32_t room = entity::Space_823DA328(garden::gardenMainGetGarden(), helper);
      if (room - static_cast<uint32_t>(List(shop).listSize) == 0) {
        available = 0;
        place = false;
      }
    }
    if (place && available != 0) {
      if (IsTagClass(avatar, kClassSeed)) {
        uint32_t hasSeedHole = 0;
        const uint32_t plantBits = net::netPackPinataCompressBoolFrom(buffer, &plantAfterBuy, bits) + bits;
        const uint32_t holeBit = net::netPackPinataCompressBoolFrom(buffer, &hasSeedHole, plantBits) + plantBits;
        if (hasSeedHole != 0) {
          obj::gameIdComplete_s id{};
          AvatarFrom(buffer, &id, holeBit);
          seedHole = FindOwner(&id);
        }
      }
      inst = supportPinataShopPlaceItem(marker, avatar, &pos, &rot, ShopOfKey(static_cast<int8_t>(key)), 1, 0);
      if (inst != nullptr && plantAfterBuy != 0) {
        entity::entityAvatarPinataSeedInst_s* const seed = entity::SeedOf(inst);  // only a seed is placed to be planted
        seed->plantOnBuy = 1;
        if (seedHole != nullptr) {
          seed->seedHole = seedHole;
          seed->wasPlantedInASeedHole = 1;
          entity::entityAvatarPinataSeedHoleSetShopSeed(seedHole, inst);
        }
      }
    }
  }
  supportPinataShopNetSyncSendPlacementReply(inst != nullptr ? 1u : 0u, available, inst, key);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825982B8, meHandlePlaceRequest);

// supportPinataShopNetSyncSendPlacementReply(placed, available, inst, key): the host's answer to a placement: the
// placed item's game id, or whether the garden had room.
void supportPinataShopNetSyncSendPlacementReply(uint32_t placed, uint32_t available, avatar::avatarInst_s* inst, uint32_t key) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t boolBits = PackFlag(buffer, placed, 0);
  uint32_t bits;
  if (placed != 0) {
    AvatarTo(buffer, inst, boolBits);
    bits = boolBits + kGameIdBits;
  } else {
    bits = net::netPackPinataCompressBoolTo(buffer, available, boolBits) + boolBits;
  }
  SendToMember(static_cast<uint8_t>(key), kMsgPlaceReply, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825986A8, supportPinataShopNetSyncSendPlacementReply);

// meHandlePlaceReply(msg, bit): the host's answer to this box's placement: the placed item is put on the shop's list
// once its game id is known here, or the garden full message shows; the marker stops waiting.
void meHandlePlaceReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t available = 1;
  uint32_t placed = 0;
  uint32_t extraBits = 0;
  cursor::cursorMarker_s* const marker = MarkerOf(ActiveLocalCursor());
  CarriedAvatar(marker);
  const uint32_t shop = ShopOfKey(MarkerKey(marker));
  if (shop == kServiceCount) {
    return;
  }
  uint8_t* const buffer = Unpack(msg, bit, nullptr, &extraBits);
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &placed, 0);
  if (placed != 0) {
    obj::gameIdComplete_s id{};
    AvatarFrom(buffer, &id, bits);
    game::gameIdPatchupAddTask(&id, nullptr, meBuyItemPatchupCallback, cursor::cursorMarkerGetCursor(marker));
  } else {
    net::netPackPinataCompressBoolFrom(buffer, &available, bits);
    if (available == 0) {
      meShowGardenFullMessage(marker, shop);
    }
    StopWaiting(marker);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82598838, meHandlePlaceReply);

// supportPinataShopNetSyncSendUndoPlacement(cursor, avatar): a client asks the host to take back a placed item.
void supportPinataShopNetSyncSendUndoPlacement(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, avatar, 0, 0);
  const uint32_t value = CursorKeyWord(cursor);
  PackKey(buffer, &value, kGameIdBits);
  SendToHost(kMsgPlaceUndo, buffer, KeyPackBits() + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825989F8, supportPinataShopNetSyncSendUndoPlacement);

// meHandlePlaceUndo(msg, bit): the host takes back a client's last placed item: off the shop's list and out of the
// scene, then acknowledged.
void meHandlePlaceUndo(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  UnpackKey(buffer, &key, kGameIdBits);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  KeyWaiting(key) = 0;
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop != kServiceCount) {
      supportPinataShopItem_s item{};
      supportPinataShopPopItemFromList(&item, shop);
      scene::sceneAvatarRemoveInstX(inst);
    }
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82598B00, meHandlePlaceUndo);

// supportPinataShopNetSyncSendBuyCancel(cursor): a client tells the host its player gave up the purchase.
void supportPinataShopNetSyncSendBuyCancel(cursor::cursorInst_s* cursor) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t bits = PackCursorKey(buffer, cursor);
  SendToHost(kMsgBuyCancel, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82598C78, supportPinataShopNetSyncSendBuyCancel);

// meHandleBuyCancel(msg, bit): the host takes the cancelled purchase's items out of the garden, then acknowledges.
void meHandleBuyCancel(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  KeyWaiting(key) = 0;
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop != kServiceCount) {
      supportPinataShopDeleteItemsOnListFromGarden(shop);
    }
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82598D80, meHandleBuyCancel);

// supportPinataShopNetSyncSendBuy(cursor, user): a client tells the host its player paid.
void supportPinataShopNetSyncSendBuy(cursor::cursorInst_s* cursor, uint32_t user) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = user;
  live::netPackInst_s* const buyerPack = net::netPackGetPinataUserPack();
  CompressTo(buyerPack, buffer, &value, 0, 0);
  value = CursorKeyWord(cursor);
  const uint32_t buyerBits = FirstEntryBits(buyerPack);
  PackKey(buffer, &value, buyerBits);
  SendToHost(kMsgBuy, buffer, KeyPackBits() + buyerBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82598EC0, supportPinataShopNetSyncSendBuy);

// meHandleBuy(msg, bit): the host gives a client's bought items to the garden, then acknowledges.
void meHandleBuy(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t user = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const buyerPack = net::netPackGetPinataUserPack();
  CompressFrom(buyerPack, buffer, &user, 0, 0);
  UnpackKey(buffer, &key, FirstEntryBits(buyerPack));
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  ReleaseDataBuffer(buffer);
  if (cursor == nullptr) {
    return;
  }
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop != kServiceCount) {
    supportPinataShopGiveItemsOnListToGarden(1, shop, user);
  }
  SendAck(cursor);
}
DETIP_NATIVE(sub_82598FE8, meHandleBuy);

// supportPinataShopNetSyncRequestMarkupForSale(cursor, avatar): a client asks the host to mark an item for sale.
void supportPinataShopNetSyncRequestMarkupForSale(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  AvatarTo(buffer, avatar, keyBits);
  SendToHost(kMsgSellRequest, buffer, keyBits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599150, supportPinataShopNetSyncRequestMarkupForSale);

// meHandleSellRequest(msg, bit): the host marks a client's item for sale when it may be sold (not a valid food source),
// putting it on the shop's list at its value, and answers.
void meHandleSellRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t keyBits = UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  AvatarFrom(buffer, &id, keyBits);
  KeyWaiting(key) = kWaitingSell;
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop == kServiceCount) {
      SendAck(cursor);
    } else {
      uint32_t sold = 0;
      avatar::avatarInst_s* const inst = FindOwner(&id);
      if (inst != nullptr && !avatar::IsBeingDeleted(inst)) {
        int32_t food = 0;
        scene::scenePinataFoodSource_s* const source = supportPinataMsg_Send_GetFoodSource(inst);
        if (source != nullptr) {
          food = scene::scenePinataFoodSourceGetValid(source);
        }
        if (!avatar::IsBeingDeleted(inst) && food == 0 && supportPinataShopCanItemReallyBeMarkedForSale(inst) != 0) {
          const int32_t value = supportPinataMsg_Send_CalculateValue(inst, 0, 1);
          if (supportPinataShopPushItemOnList(inst, value, shop, 0) != 0) {
            supportPinataShopSetMarkedForSale(inst, 1);
            sold = 1;
          }
        }
      }
      supportPinataShopNetSyncReplyMarkupForSale(sold, &id, key);
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599260, meHandleSellRequest);

// supportPinataShopNetSyncReplyMarkupForSale(sold, id, key): the host's answer to a sale request.
void supportPinataShopNetSyncReplyMarkupForSale(uint32_t sold, const obj::gameIdComplete_s* id, uint32_t key) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t boolBits = PackFlag(buffer, sold, 0);
  const uint32_t keyBit = net::netPackCommonAvatarTo(buffer, id, boolBits, 1) + boolBits;
  PackKeyByte(buffer, key, keyBit);
  SendToMember(static_cast<uint8_t>(key), kMsgSellReply, buffer, KeyPackBits() + keyBit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599478, supportPinataShopNetSyncReplyMarkupForSale);

// meHandleSellReply(msg, bit): the host marked this box's item for sale: it goes on the shop's list here too, the
// marker's total and count grow, and the player is credited half its value (debited when buying back).
void meHandleSellReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t sold = 0;
  uint32_t extraBits = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit, nullptr, &extraBits);
  const uint32_t boolBits = net::netPackPinataCompressBoolFrom(buffer, &sold, 0);
  AvatarFrom(buffer, &id, boolBits);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  UnpackKey(buffer, &key, boolBits + kGameIdBits);
  cursor::cursorMarker_s* const marker = MarkerOf(KeyCursor(key));
  StopWaiting(marker);
  ReleaseDataBuffer(buffer);
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop == kServiceCount || sold == 0 || inst == nullptr || avatar::IsBeingDeleted(inst)) {
    return;
  }
  supportPinataShopPushItemOnList(inst, marker->shopPrice, shop, 0);
  // Retail quirk: with the list empty the original reads the last item from guest address 0; natively there is none.
  const ds::dsList2_s& list = List(shop);
  supportPinataShopItem_s* const last = ItemsEnd(list) != ItemsBegin(list) ? ItemsEnd(list) - 1 : nullptr;
  avatar::avatarInst_s* const item = last != nullptr ? last->avatar.get() : nullptr;
  supportPinataShopSetMarkedForSale(item, 1);
  cursor::cursorMarkerShopPerformMarkupInterfaceActions(marker, item, kMarkupAction, kMarkupMode, List(shop).listSize == 0 ? 1u : 0u);
  const uint32_t total = static_cast<uint32_t>(marker->shopTotal);
  ui::uiShopDisplayBox_s* const box = ShopBox(marker);
  const int32_t price = last != nullptr ? last->data : 0;
  ++marker->shopCount;
  marker->shopTotal = static_cast<int32_t>(total + static_cast<uint32_t>(price));
  if (box != nullptr) {
    supportPinataXuiTextSetFormatted(box, static_cast<int32_t>(total + static_cast<uint32_t>(price)));
  }
  int32_t amount = price;
  if (price >= 0) {
    const float scaled = static_cast<float>(price) * 0.5f;
    amount = price - static_cast<int32_t>(scaled);
  }
  player::playerInst_s* const player = marker->shopPlayer.get();
  if (marker->mode == kModeSell) {
    if (amount > 0) {
      player::playerCreditsCredit(player, static_cast<uint32_t>(amount));
    } else {
      player::playerCreditsDebit(player, static_cast<uint32_t>(-amount));
    }
  } else {
    player::playerCreditsDebit(player, static_cast<uint32_t>(amount));
  }
  cursor::cursorMarkerShopUpdateCheckOutButton(marker, cursor::cursorMarkerGetActiveToken(marker), kCheckoutSell);
  SendCheckoutDone();
}
DETIP_NATIVE(sub_82599618, meHandleSellReply);

// meHandleSellUndo(msg, bit): the host takes a client's last marked item off the shop's list and unmarks it when it is
// the item named, then acknowledges.
void meHandleSellUndo(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  UnpackKey(buffer, &key, kGameIdBits);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  KeyWaiting(key) = kWaitingSell;
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop != kServiceCount) {
    supportPinataShopItem_s item{};
    if (supportPinataShopPopItemFromList(&item, shop) != 0) {
      avatar::avatarInst_s* const avatar = item.avatar;
      const obj::gameIdComplete_s& own = avatar->objectInstance._id.complete;
      if (own.key == id.key && own.id == id.id && own.unknown_03 == id.unknown_03 && own.save == id.save) {
        supportPinataShopSetMarkedForSale(avatar, 0);
      }
    }
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825998E0, meHandleSellUndo);

// supportPinataShopNetSyncSendDeleteSell(cursor, avatar): a client asks the host to unmark an item for sale.
void supportPinataShopNetSyncSendDeleteSell(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, avatar, 0, 0);
  const uint32_t value = CursorKeyWord(cursor);
  PackKey(buffer, &value, kGameIdBits);
  SendToHost(kMsgSellDelete, buffer, KeyPackBits() + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599A90, supportPinataShopNetSyncSendDeleteSell);

// meHandleSellDelete(msg, bit): the host takes a client's item off the shop's list and unmarks it, then acknowledges.
void meHandleSellDelete(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  UnpackKey(buffer, &key, kGameIdBits);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  KeyWaiting(key) = kWaitingSell;
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop != kServiceCount && inst != nullptr && supportPinataShopDeleteItemFromList(inst, nullptr, shop) != 0) {
      supportPinataShopSetMarkedForSale(inst, 0);
    }
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599B98, meHandleSellDelete);

// supportPinataShopNetSyncSendSellCancel(cursor, wantAck): a client tells the host its player gave up the sale.
void supportPinataShopNetSyncSendSellCancel(cursor::cursorInst_s* cursor, uint32_t wantAck) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t boolBits = PackFlag(buffer, wantAck, 0);
  const uint32_t value = CursorKeyWord(cursor);
  PackKey(buffer, &value, boolBits);
  SendToHost(kMsgSellCancel, buffer, KeyPackBits() + boolBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599D28, supportPinataShopNetSyncSendSellCancel);

// meHandleSellCancel(msg, bit): the host unmarks the cancelled sale's items, acknowledging when asked to.
void meHandleSellCancel(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t wantAck = 0;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t boolBits = net::netPackPinataCompressBoolFrom(buffer, &wantAck, 0);
  UnpackKey(buffer, &key, boolBits);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  KeyWaiting(key) = kWaitingSell;
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop != kServiceCount) {
      supportPinataShopGiveItemsOnListToGarden(0, shop, 0);
    }
    if (shop == kServiceCount || wantAck != 0) {
      SendAck(cursor);
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599E58, meHandleSellCancel);

// supportPinataShopNetSyncSendSell(cursor): a client tells the host its player sold the marked items (the message's
// fixed data is a word of -1).
void supportPinataShopNetSyncSendSell(cursor::cursorInst_s* cursor) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t bits = PackCursorKey(buffer, cursor);
  const uint32_t data = 0xFFFFFFFFu;
  SendToHost(kMsgSell, buffer, bits, &data);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82599FC0, supportPinataShopNetSyncSendSell);

// meHandleSell(msg, bit): the host pays a client's player half the value of its sold items, plays the coins and takes
// the items out of the garden, then acknowledges.
void meHandleSell(live::liveMsg_s* msg, uint32_t bit) {
  alignas(4) uint8_t header[4] = {};
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit, header);
  UnpackKey(buffer, &key, 0);
  KeyWaiting(key) = kWaitingSell;
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  const int32_t player = static_cast<int8_t>(key);
  const uint32_t shop = ShopOfKey(player);
  if (shop != kServiceCount) {
    int32_t half = 0;
    int32_t rest = 0;
    supportPinataShop_meSplitListValue(ShopOfKey(player), &half, &rest);
    if (half > 0) {
      player::playerCreditsCredit(player::playerInstGetFromKey(0), static_cast<uint32_t>(half));
      char cue[kCueNameSize] = {};
      std::memcpy(cue, kCoinsCue, sizeof(kCoinsCue));
      app::appScene_s* const scene = ui::uiXuiSystemGetSceneWorkspace(ui::uiSystemInstGetXuiSystem(), 0);
      const uint32_t token = audio::audioCueIdGetToken(cue);
      scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kFullVolume);
    }
    supportPinataShopDeleteItemsOnListFromGarden(ShopOfKey(player));
  }
  if (cursor != nullptr) {
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259A0D0, meHandleSell);

// supportPinataShopNetSyncRequestMarkForCallout(cursor, avatar, properties): a client asks the host to mark an item for
// a callout.
void supportPinataShopNetSyncRequestMarkForCallout(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t properties) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  AvatarTo(buffer, avatar, keyBits);
  const uint32_t bit = keyBits + kGameIdBits;
  live::netPackInst_s* const propertiesPack = net::netPackGetShopPropertiesPack();
  CompressTo(propertiesPack, buffer, &properties, 0, bit);
  SendToHost(kMsgMarkForCalloutRequest, buffer, PackBits(propertiesPack) + bit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259A2F8, supportPinataShopNetSyncRequestMarkForCallout);

// meHandleMarkForCalloutRequest(msg, bit): the host marks a client's item for its shop's callout when it may be (at the
// tinker only when the garden has room for what it becomes), putting it on the list, and answers.
void meHandleMarkForCalloutRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t properties = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t keyBits = UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  AvatarFrom(buffer, &id, keyBits);
  CompressFrom(net::netPackGetShopPropertiesPack(), buffer, &properties, 0, keyBits + kGameIdBits);
  ReleaseDataBuffer(buffer);
  KeyWaiting(key) = 0;
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop == kServiceCount) {
    SendAck(cursor);
    return;
  }
  uint32_t marked = 0;
  uint32_t available = 1;
  avatar::avatarInst_s* const inst = FindOwner(&id);
  if (inst != nullptr && !avatar::IsBeingDeleted(inst) && supportPinataShopCanItemReallyBeMarkedForCallout(inst, shop) != 0) {
    if (shop == kServiceTinker) {
      available = static_cast<uint32_t>(supportPinataShop_meIsTagAvailableWithList(kServiceTinker, inst));
    }
    if (available != 0) {
      supportPinataShopMarkAvatarForCallout(inst, properties);
      supportPinataShopPushItemOnList(inst, 0, shop, 0);
      marked = 1;
    }
  }
  supportPinataShopNetSyncSendMarkForCalloutReply(key, &id, marked, available);
}
DETIP_NATIVE(sub_8259A430, meHandleMarkForCalloutRequest);

// supportPinataShopNetSyncSendMarkForCalloutReply(key, id, marked, available): the host's answer to a callout mark.
void supportPinataShopNetSyncSendMarkForCalloutReply(uint32_t key, const obj::gameIdComplete_s* id, uint32_t marked, uint32_t available) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t idBits = net::netPackCommonAvatarTo(buffer, id, 0, 1);
  const uint32_t availableBit = PackFlag(buffer, marked, idBits) + idBits;
  const uint32_t keyBit = PackFlag(buffer, available, availableBit) + availableBit;
  PackKeyByte(buffer, key, keyBit);
  SendToMember(static_cast<uint8_t>(key), kMsgMarkForCalloutReply, buffer, KeyPackBits() + keyBit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259A640, supportPinataShopNetSyncSendMarkForCalloutReply);

// meHandleMarkForCalloutReply(msg, bit): the host's answer to this box's callout mark: the item goes on the list and is
// marked here, or the refusal sound plays, or the unmark speech shows.
void meHandleMarkForCalloutReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t marked = 0;
  uint32_t available = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  const uint32_t markedBit = net::netPackPinataCompressBoolFrom(buffer, &marked, kGameIdBits) + kGameIdBits;
  const uint32_t keyBit = net::netPackPinataCompressBoolFrom(buffer, &available, markedBit) + markedBit;
  UnpackKey(buffer, &key, keyBit);
  ReleaseDataBuffer(buffer);
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop == kServiceCount) {
    return;
  }
  cursor::cursorMarker_s* const marker = MarkerOf(KeyCursor(key));
  StopWaiting(marker);
  if (marked != 0) {
    avatar::avatarInst_s* const inst = FindOwner(&id);
    if (inst == nullptr) {
      player::mePlayAccessDeniedSound();
      return;
    }
    supportPinataShopPushItemOnList(inst, marker->shopPrice, shop, 0);
    marker->shopCost = marker->shopPrice;
    supportPinataShopMarkAvatarForCallout(inst, marker->gift.imageSize);
    cursor::cursorMarkerShopUpdateUIForCalloutMarkup(marker, inst);
    return;
  }
  if (available != 0) {
    player::mePlayAccessDeniedSound();
    return;
  }
  cursor::cursorMarkerShopShowUnmarkSpeech(MarkerOf(ActiveLocalCursor()));
}
DETIP_NATIVE(sub_8259A818, meHandleMarkForCalloutReply);

// supportPinataShopNetSyncRequestUnmarkForCallout(cursor, avatar, properties): a client asks the host to unmark a
// callout. Retail quirk: the properties are overwritten with 240 (every callout property) before they are packed.
void supportPinataShopNetSyncRequestUnmarkForCallout(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t properties) {
  properties = kPropertiesUnmark;
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  AvatarTo(buffer, avatar, keyBits);
  const uint32_t bit = keyBits + kGameIdBits;
  live::netPackInst_s* const propertiesPack = net::netPackGetShopPropertiesPack();
  CompressTo(propertiesPack, buffer, &properties, 0, bit);
  SendToHost(kMsgUnmarkForCalloutRequest, buffer, PackBits(propertiesPack) + bit);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259AA50, supportPinataShopNetSyncRequestUnmarkForCallout);

// meHandleUnmarkForCalloutRequest(msg, bit): the host unmarks a client's callout item and takes it off the list, then
// acknowledges.
void meHandleUnmarkForCalloutRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t properties = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t keyBits = UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  AvatarFrom(buffer, &id, keyBits);
  CompressFrom(net::netPackGetShopPropertiesPack(), buffer, &properties, 0, keyBits + kGameIdBits);
  KeyWaiting(key) = 0;
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop != kServiceCount) {
      avatar::avatarInst_s* const inst = FindOwner(&id);
      if (inst != nullptr) {
        supportPinataShopUnmarkAvatarForCallout(inst, properties);
        supportPinataShopDeleteItemFromList(inst, nullptr, shop);
      }
    }
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259AB90, meHandleUnmarkForCalloutRequest);

// supportPinataShopNetSyncSendUnmarkAllCallout(cursor): a client asks the host to unmark all its callouts.
void supportPinataShopNetSyncSendUnmarkAllCallout(cursor::cursorInst_s* cursor) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t bits = PackCursorKey(buffer, cursor);
  SendToHost(kMsgUnmarkAllCallout, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259AD38, supportPinataShopNetSyncSendUnmarkAllCallout);

// meHandleUnmarkAllCallout(msg, bit): the host unmarks all of a client's callouts, then acknowledges.
void meHandleUnmarkAllCallout(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  if (cursor != nullptr) {
    const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
    if (shop != kServiceCount) {
      supportPinataShopUnmarkAllCallout(key, shop);
    }
    SendAck(cursor);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259AE40, meHandleUnmarkAllCallout);

// supportPinataShopNetSyncSendPlaceCarriedItemRequest(): a client asks the host to put down the item the local cursor
// carries, at the cursor. (The original leaves the send's result in r3, which no caller reads.)
void supportPinataShopNetSyncSendPlaceCarriedItemRequest() {
  uint8_t* const buffer = GetDataBuffer(1);
  cursor::cursorInst_s* const cursor = ActiveLocalCursor();
  const uint32_t keyBits = PackCursorKey(buffer, cursor);
  avatar::avatarInst_s* const avatar = CarriedAvatar(MarkerOf(cursor));
  const float yaw = WrappedYaw(avatar);
  live::netPackInst_s* const anglePack = net::netPackGetShopAnglePack();
  CompressTo(anglePack, buffer, &yaw, 0, keyBits);
  const uint32_t bits = PackBits(anglePack) + keyBits;
  const uint32_t posBits = ml::mlNetPosXZCompressTo(buffer, cursor::cursorInstGetPos(cursor), bits, cursor::cursorInstGetScene(cursor), 1);
  SendToHost(kMsgPlaceCarriedRequest, buffer, posBits + bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259AF78, supportPinataShopNetSyncSendPlaceCarriedItemRequest);

// _supportPinataShopNetSyncHandlePlaceCarriedItemRequest(msg, bit): the host moves a client's cursor where it asked and
// puts its carried item down there when the garden has room: placed anew, a new animal named and made a resident, the
// carried one removed, the marker recoiled. Then it answers.
void _supportPinataShopNetSyncHandlePlaceCarriedItemRequest(live::liveMsg_s* msg, uint32_t bit) {
  float angle = kAngleZero;
  uint8_t key = 0;
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t keyBits = UnpackKey(buffer, &key, 0);
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  live::netPackInst_s* const anglePack = net::netPackGetShopAnglePack();
  CompressFrom(anglePack, buffer, &angle, 0, keyBits);
  if (cursor != nullptr) {
    ml::mlVec netPos{};
    ml::mlNetPosXZCompressFrom(buffer, &netPos, PackBits(anglePack) + keyBits, cursor::cursorInstGetScene(cursor), 1);
    ml::mlVec at{};
    at.y = cursor::cursorInstGetPos(cursor)->y;
    at.x = netPos.x;
    at.z = netPos.z;
    cursor::cursorInstSetPosAndRot(cursor, &at, nullptr, 0);
  }
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (shop != kServiceCount && cursor != nullptr) {
    uint32_t placed = 0;
    uint32_t available = 1;
    cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
    avatar::avatarInst_s* const avatar = cursor::cursorMarkerGetPickedUp(marker);
    if (avatar != nullptr) {
      const ml::mlVec* const pos = cursor::cursorInstGetPos(cursor);
      ml::mlRot_s rot{};
      rot = {kAngleZero, angle, kAngleZero};
      if (garden::gardenBudgetGetIsTagAvailable(avatar->_pinata.tag, static_cast<int32_t>(avatar->_pinata.tagClass)) == 0) {
        available = 0;
      } else if (avatar->scene != nullptr) {
        avatar::avatarInst_s* const inst = supportPinataAvatarPlace(avatar, pos);
        if (inst != nullptr) {
          pinataobj::pinataobjPlaceHere(inst, pos, &rot);
          placed = 1;
          if (IsTagClass(inst, kClassAnimal)) {
            if (avatar::avatarInstGetJuice(inst)->userDefinedName == nullptr) {
              pinatajuice::pinatajuiceRenameAvatar(inst, ui::uiGameAvatarGetDefaultNameForAvatar(inst, 0));
            }
            ui::uiGameAvatarNewResident(inst, kResidentByPlacement);
            scene::sceneAvatarRemoveInstX(avatar);
            cursor::cursorMarkerRecoil(marker, 0, 0);
          }
        }
      }
    }
    meSendPlaceCarriedItemReply(key, placed, available);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259B170, _supportPinataShopNetSyncHandlePlaceCarriedItemRequest);

// meSendPlaceCarriedItemReply(key, placed, available): the host's answer to putting down a carried item.
void meSendPlaceCarriedItemReply(uint32_t key, uint32_t placed, uint32_t available) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t boolBits = PackFlag(buffer, placed, 0);
  const uint32_t bits = PackFlag(buffer, available, boolBits) + boolBits;
  SendToMember(static_cast<uint8_t>(key), kMsgPlaceCarriedReply, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259B408, meSendPlaceCarriedItemReply);

// _supportPinataShopNetSyncHandlePlaceCarriedItemReply(msg, bit): the host's answer about this box's carried item (also
// the handler of 355): placed, the garden full message, or the refusal sound. The marker stops waiting.
void _supportPinataShopNetSyncHandlePlaceCarriedItemReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t placed = 0;
  uint32_t available = 0;
  cursor::cursorInst_s* const cursor = LocalCursor(garden::gardenMainGetTopMostGardenScene());
  const uint32_t shop = ShopOfKey(CursorKey(cursor));
  if (shop == kServiceCount) {
    StopWaiting(MarkerOf(cursor));
    return;
  }
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t placedBits = net::netPackPinataCompressBoolFrom(buffer, &placed, 0);
  net::netPackPinataCompressBoolFrom(buffer, &available, placedBits);
  ReleaseDataBuffer(buffer);
  cursor::cursorMarker_s* const marker = MarkerOf(cursor);
  StopWaiting(marker);
  if (placed != 0) {
    cursor::cursorMarkerShopDebugOrHunterPlacementComplete(marker);
  } else if (available == 0) {
    meShowGardenFullMessage(marker, shop);
  } else {
    player::mePlayAccessDeniedSound();
  }
}
DETIP_NATIVE(sub_8259B598, _supportPinataShopNetSyncHandlePlaceCarriedItemReply);

// supportPinataShopNetSyncSendMustRemoveItemFromList(key, avatar): the host tells a client an item must leave its list.
void supportPinataShopNetSyncSendMustRemoveItemFromList(uint32_t key, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, avatar, 0);
  SendToMember(static_cast<uint8_t>(key), kMsgMustRemoveItem, buffer, kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259B720, supportPinataShopNetSyncSendMustRemoveItemFromList);

// supportPinataShopNetSyncSendSetMarkedForSale(avatar, marked): the host tells every member an item's sale mark.
void supportPinataShopNetSyncSendSetMarkedForSale(avatar::avatarInst_s* avatar, uint32_t marked) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, avatar, 0);
  const uint32_t boolBits = PackFlag(buffer, marked, kGameIdBits);
  SendToMembers(kMsgSetMarkedForSale, buffer, boolBits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259B850, supportPinataShopNetSyncSendSetMarkedForSale);

// meHandleSetMarkedForSale(msg, bit): an item's sale mark from the host.
void meHandleSetMarkedForSale(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t marked = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  net::netPackPinataCompressBoolFrom(buffer, &marked, kGameIdBits);
  if (inst != nullptr) {
    supportPinataShopSetMarkedForSale(inst, marked);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259B9D8, meHandleSetMarkedForSale);

// supportPinataShopNetSyncRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(avatar, service): a client asks the host to
// unmark a doctor's or tinker's item from outside the shop.
void supportPinataShopNetSyncRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(avatar::avatarInst_s* avatar, uint32_t service) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, avatar, 0);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressTo(servicePack, buffer, &service, 0, kGameIdBits);
  SendToHost(kMsgRequestUnmark, buffer, FirstEntryBits(servicePack) + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259BAA8, supportPinataShopNetSyncRequestUnmarkItemForDoctorOrTinkerWhileNotInShop);

// meHandleRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(msg, bit): the host unmarks the item, through the marker of
// the local cursor of the item's scene.
void meHandleRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t service = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  CompressFrom(net::netPackGetPinataServicePack(), buffer, &service, 0, kGameIdBits);
  if (inst != nullptr) {
    supportPinataShopUnMarkItemForDoctorOrTinkerWhileNotInShop(MarkerOf(LocalCursor(inst->scene)), inst, service);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259BBB0, meHandleRequestUnmarkItemForDoctorOrTinkerWhileNotInShop);

// supportPinataShopNetSyncSendBoughtTotemPiece(tag): a client tells the host it bought a totem pole piece.
void supportPinataShopNetSyncSendBoughtTotemPiece(int32_t tag) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t value = static_cast<uint32_t>(tag);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressTo(tagPack, buffer, &value, 0, 0);
  SendToHost(kMsgBoughtTotemPiece, buffer, FirstEntryBits(tagPack));
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259BCB8, supportPinataShopNetSyncSendBoughtTotemPiece);

// supportPinataShopNetSync_meSendTotemPiece(piece, slot): the host tells every member a totem pole piece (an obstacle
// removal) was bought in a shop.
void supportPinataShopNetSync_meSendTotemPiece(uint32_t piece, uint32_t slot) {
  uint8_t* const buffer = GetDataBuffer(1);
  uint32_t value = piece;
  live::netPackInst_s* const piecePack = net::netPackGetPinataRequirementsPack();
  CompressTo(piecePack, buffer, &value, 0, 0);
  value = slot;
  const uint32_t pieceBits = PackBits(piecePack);
  live::netPackInst_s* const servicePack = net::netPackGetPinataServicePack();
  CompressTo(servicePack, buffer, &value, 0, pieceBits);
  SendToMembers(kMsgTotemPiece, buffer, FirstEntryBits(servicePack) + pieceBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259BDC0, supportPinataShopNetSync_meSendTotemPiece);

// meHandleBoughtTotemPiece(msg, bit): a totem pole piece bought: the host's player is told its stat, and the shop's
// budget entry in the garden cleared.
void meHandleBoughtTotemPiece(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t piece = 0;
  uint32_t slot = 0;
  player::playerInst_s* const player = player::playerMainGetHost();
  uint8_t* const buffer = Unpack(msg, bit);
  live::netPackInst_s* const piecePack = net::netPackGetPinataRequirementsPack();
  CompressFrom(piecePack, buffer, &piece, 0, 0);
  CompressFrom(net::netPackGetPinataServicePack(), buffer, &slot, 0, PackBits(piecePack));
  ReleaseDataBuffer(buffer);
  const uint32_t stat = ui::uiGameShopObstacleGetStat(piece);
  if (player != nullptr) {
    ShopMsgStorage storage;
    PlayerStatMsg_s* const set = NewShopMsg<PlayerStatMsg_s>(storage, kMsgPlayerStat);
    set->stat = stat;
    set->value = 1;
    player::playerInstSendMessage(player, set);
  }
  *garden::gardenMainGetShopBudgetEntry(garden::gardenMainGetGarden(), static_cast<int32_t>(slot)) = -1;
}
DETIP_NATIVE(sub_8259BF48, meHandleBoughtTotemPiece);

// supportPinataShopNetSync_meSendRemoveCalloutItem(key, avatar): the host tells a client a doctor's item leaves its
// list.
void supportPinataShopNetSync_meSendRemoveCalloutItem(uint32_t key, avatar::avatarInst_s* avatar) {
  uint8_t* const buffer = GetDataBuffer(1);
  PackKeyByte(buffer, key, 0);
  const uint32_t keyBits = KeyPackBits();
  AvatarTo(buffer, avatar, keyBits);
  SendToMember(static_cast<uint8_t>(key), kMsgRemoveCalloutItem, buffer, keyBits + kGameIdBits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8259C070, supportPinataShopNetSync_meSendRemoveCalloutItem);

// supportPinataShopNetSync_meHandleRemoveCalloutItem(msg, bit): a doctor's item taken off this box's list, its marker
// told.
void supportPinataShopNetSync_meHandleRemoveCalloutItem(live::liveMsg_s* msg, uint32_t bit) {
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t keyBits = UnpackKey(buffer, &key, 0);
  AvatarFrom(buffer, &id, keyBits);
  avatar::avatarInst_s* const inst = FindOwner(&id);
  ReleaseDataBuffer(buffer);
  if (ShopOfKey(static_cast<int8_t>(key)) != kServiceDoctor) {
    return;
  }
  cursor::cursorInst_s* const cursor = KeyCursor(key);
  if (cursor == nullptr) {
    return;
  }
  int32_t data = 0;
  if (supportPinataShopDeleteItemFromList(inst, &data, kServiceDoctor) != 0) {
    cursor::cursorMarkerShopHandleItemOnListBeingRemoved(cursor::cursorInstGetMarker(cursor), data, inst, kServiceDoctor);
  }
}
DETIP_NATIVE(sub_8259C1D0, supportPinataShopNetSync_meHandleRemoveCalloutItem);

// meShopNetSyncMsgHandler(user, msg, bit): the shop messages (331 to 362) handed to their handlers. Returns 0.
uint32_t meShopNetSyncMsgHandler(const void* user, live::liveMsg_s* msg, uint32_t bit) {
  (void)user;
  uint32_t id = 0;
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, &id, 0, bit);
  id &= kMsgIdMask;
  if (id - kFirstShopMsg > kLastShopIndex) {
    return 0;
  }
  switch (id) {
    case kMsgPlaceRequest:
      meHandlePlaceRequest(msg, bit);
      break;
    case kMsgPlaceReply:
      meHandlePlaceReply(msg, bit);
      break;
    case kMsgMarkForCalloutRequest:
      meHandleMarkForCalloutRequest(msg, bit);
      break;
    case kMsgMarkForCalloutReply:
      meHandleMarkForCalloutReply(msg, bit);
      break;
    case kMsgUnmarkForCalloutRequest:
      meHandleUnmarkForCalloutRequest(msg, bit);
      break;
    case kMsgUnmarkAllCallout:
      meHandleUnmarkAllCallout(msg, bit);
      break;
    case kMsgPlaceUndo:
      meHandlePlaceUndo(msg, bit);
      break;
    case kMsgBuyCancel:
      meHandleBuyCancel(msg, bit);
      break;
    case kMsgBuy:
      meHandleBuy(msg, bit);
      break;
    case kMsgSellRequest:
      meHandleSellRequest(msg, bit);
      break;
    case kMsgSellReply:
      meHandleSellReply(msg, bit);
      break;
    case kMsgSellUndo:
      meHandleSellUndo(msg, bit);
      break;
    case kMsgSellDelete:
      meHandleSellDelete(msg, bit);
      break;
    case kMsgSellCancel:
      meHandleSellCancel(msg, bit);
      break;
    case kMsgSell:
      meHandleSell(msg, bit);
      break;
    case kMsgBuyAccessoryRequest:
      _supportPinataShopNetSyncPetShopHandleBuyAccessoryRequest(msg, bit);
      break;
    case kMsgBuyAccessoryReply:
      _supportPinataShopNetSyncPetShopHandleBuyAccessoryReply(msg, bit);
      break;
    case kMsgSellAccessoryRequest:
      _supportPinataShopNetSyncPetShopHandleSellAccessoryRequest(msg, bit);
      break;
    case kMsgSellAccessoryReply:
      _supportPinataShopNetSyncPetShopHandleSellAccessoryReply(msg, bit);
      break;
    case kMsgSwapAccessoryRequest:
      _supportPinataShopNetSyncPetShopHandleSwapAccessoryRequest(msg, bit);
      break;
    case kMsgSwapAccessoryReply:
      _supportPinataShopNetSyncPetShopHandleSwapAccessoryReply(msg, bit);
      break;
    case kMsgHunterLeft: {
      // Retail quirk: the hunter controller is not tested for null.
      reinterpret_cast<entity::scenecontrol::entitySceneControlPinataHunterInst_s*>(supportPinataSceneGetHunterController())->sentByPlayer = kKeyNobodyByte;
      supportPinataServiceSetServiceInUse(0, kServiceHunter, static_cast<uint32_t>(kServiceKeyNobody));
      break;
    }
    case kMsgPlaceCarriedRequest:
      _supportPinataShopNetSyncHandlePlaceCarriedItemRequest(msg, bit);
      break;
    case kMsgPlaceCarriedReply:
    case kMsgMustRemoveItem:
      _supportPinataShopNetSyncHandlePlaceCarriedItemReply(msg, bit);
      break;
    case kMsgSetMarkedForSale:
      meHandleSetMarkedForSale(msg, bit);
      break;
    case kMsgRequestUnmark:
      meHandleRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(msg, bit);
      break;
    case kMsgQuote:
      _supportPinataShopNetSyncHelpersHandleQuote(msg, bit);
      break;
    case kMsgQuoteReply:
      _supportPinataShopNetSyncHelpersHandleQuoteReply(msg, bit);
      break;
    case kMsgBoughtTotemPiece: {
      uint32_t tag = 0;
      uint8_t* const buffer = Unpack(msg, bit);
      CompressFrom(net::netPackGetPinataTagPack(), buffer, &tag, 0, 0);
      ReleaseDataBuffer(buffer);
      garden::gardenTotemPoleTryAddHead(garden::gardenMainGetGarden(), static_cast<int32_t>(tag), nullptr, 0, 1);
      break;
    }
    case kMsgTotemPiece:
      meHandleBoughtTotemPiece(msg, bit);
      break;
    case kMsgRemoveCalloutItem:
      supportPinataShopNetSync_meHandleRemoveCalloutItem(msg, bit);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_8259C350, meShopNetSyncMsgHandler);

// supportPinataShopNetSyncRollbackForUser(key): a player who left mid request has it rolled back: a purchase's items
// leave the garden, a sale's are given back to it unmarked.
void supportPinataShopNetSyncRollbackForUser(uint32_t key) {
  const int32_t player = static_cast<int8_t>(key);
  const uint8_t waiting = KeyWaiting(static_cast<uint8_t>(key));
  if (waiting == kWaitingBuy) {
    supportPinataShopDeleteItemsOnListFromGarden(ShopOfKey(player));
  } else if (waiting == kWaitingSell) {
    supportPinataShopGiveItemsOnListToGarden(0, ShopOfKey(player), 0);
  }
}
DETIP_NATIVE(sub_8259C7B0, supportPinataShopNetSyncRollbackForUser);

// meBuyItemPatchupCallback(inst, id, cursor): a bought item's game id became known here: it goes on the shop's list at
// the marker's cost, the player is billed, the checkout updates, the item takes its bought ability and the marker its
// placement action. The cursor comes as the patchup's user data.
void meBuyItemPatchupCallback(avatar::avatarInst_s* inst, const obj::gameIdComplete_s* id, void* userData) {
  (void)id;
  cursor::cursorInst_s* const cursor = static_cast<cursor::cursorInst_s*>(userData);
  if (cursor == nullptr) {
    return;
  }
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  // Retail quirk: the original returns for shop 9, which the search never gives; a player in no shop goes on as 12,
  // whose list is past the shops' lists (natively past the workspace's lists too).
  const uint32_t shop = ShopOfKey(CursorKey(cursor));
  if (shop == kShopCount) {
    return;
  }
  supportPinataShopPushItemOnList(inst, marker->shopCost, shop, 1);
  StopWaiting(marker);
  cursor::cursorMarkerShopBillPlayerForSelectedItem(marker);
  cursor::cursorMarkerShopUpdateCheckOutButton(marker, cursor::cursorMarkerGetPickedUp(marker), kCheckoutBuy);
  supportPinataMsg_Send_AbilityModify(inst, kAbilityBought, 1);
  cursor::cursorMarkerShopPerformSpecialPostPlacementAction(marker);
  SendCheckoutDone();
}
DETIP_NATIVE(sub_8259C838, meBuyItemPatchupCallback);

// meShowGardenFullMessage(marker, service): the shopkeeper says the garden (or at the inn, the inn) is full, in the
// marker's display box, made first when there is none.
void meShowGardenFullMessage(cursor::cursorMarker_s* marker, uint32_t service) {
  const uint32_t speech = static_cast<int32_t>(service) == static_cast<int32_t>(kServiceInn) ? kSpeechInnFull : kSpeechGardenFull;
  if (ShopBox(marker) == nullptr) {
    cursor::cursorMarkerInitShopDisplayBox(marker);
  }
  if (ShopBox(marker) == nullptr) {
    return;
  }
  entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s* const shop = marker->shop.get();
  if (shop == nullptr) {
    return;
  }
  pinataactor::pinataactorSpeechPhrase_s* const text = entity::scenecontrol::meGetDisplayBoxSpeechForShortcutted(shop, speech, static_cast<int32_t>(ShopOfKey(MarkerKey(marker))));
  ui::ShopDisplayBox__SetAndShowSpeech(ShopBox(marker), text);
}
DETIP_NATIVE(sub_8259C928, meShowGardenFullMessage);

}  // namespace detip::native::support
