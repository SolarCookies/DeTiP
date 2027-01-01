// support_pinata_shop_netsync_petshop, native: the pet shop's accessories over the network. A client asks the host to
// buy (346), sell (348) or swap (350) an accessory on a pinata; the host applies it, pays or charges, and answers (347,
// 349, 351) to the slot machine of the asking player. Local only for now: platform::online reports no session, so
// nothing is sent or received, but the packing and the handlers are the original's.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_types.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_shop_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_accessoriser.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

constexpr uint32_t kMsgBuyAccessoryRequest = 346;
constexpr uint32_t kMsgBuyAccessoryReply = 347;
constexpr uint32_t kMsgSellAccessoryRequest = 348;
constexpr uint32_t kMsgSellAccessoryReply = 349;
constexpr uint32_t kMsgSwapAccessoryRequest = 350;
constexpr uint32_t kMsgSwapAccessoryReply = 351;
constexpr uint32_t kMsgSwapAccessory = 498;

constexpr uint32_t kChannelSell = 4;  // the sale request goes on channel 4 (AckRequired alone)

constexpr uint32_t kReplyBuy = 0;
constexpr uint32_t kReplySwap = 2;

// A pinata at full health (its juice's +44, the original's "scale" of 1.0) and the body flag set while the doctor treats
// it (body +1156).
constexpr float kFullHealth = 1.0f;  // 0x8215C734
constexpr uint32_t kBodyFlagTreated = 116;

// The accessoriser's state once the accessory it shows was sold: no tag (1) and mode 14.
constexpr int32_t kAccessoriserNoTag = 1;
constexpr int32_t kAccessoriserNoPos = 14;

using entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s;

// The swap a pinata is asked to take (498): two words the handler clears, its answer at +12.
struct SwapAccessoryMsg_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint32_t unknown_08;
  uint32_t swapped;  // +12
};

// The shop of the local user's session key, kServiceCount when it uses none.
uint32_t LocalShop() {
  return ShopOfKey(static_cast<int8_t>(LocalSessionKey()));
}

// A bool answer at bit 0 sent to the member of key.
void SendBoolReply(uint32_t key, uint32_t msgId, uint32_t value) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t flag = value != 0 ? 1u : 0u;
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &flag, 0, 0);
  SendToMember(static_cast<uint8_t>(key), msgId, buffer, FirstEntryBits(boolPack));
  ReleaseDataBuffer(buffer);
}

// A pinata's body flags.
uint8_t* BodyFlags(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(ActorOf(actor)->body.get())->flags;
}

}  // namespace

// supportPinataShopNetSyncPetShopSendBuyAccessoryRequest(actor, tag, colour): a client asks the host to buy an
// accessory for a pinata.
void supportPinataShopNetSyncPetShopSendBuyAccessoryRequest(avatar::avatarInst_s* actor, int32_t tag, uint32_t colour) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, actor, 0);
  uint32_t value = static_cast<uint32_t>(tag);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressTo(tagPack, buffer, &value, 0, kGameIdBits);
  value = colour;
  const uint32_t colourBit = FirstEntryBits(tagPack) + kGameIdBits;
  live::netPackInst_s* const colourPack = net::netPackGetPinataColourPack();
  CompressTo(colourPack, buffer, &value, 0, colourBit);
  const uint32_t keyBit = PackBits(colourPack) + colourBit;
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, keyBit) + keyBit;
  SendToHost(kMsgBuyAccessoryRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82596E98, supportPinataShopNetSyncPetShopSendBuyAccessoryRequest);

// _supportPinataShopNetSyncPetShopHandleBuyAccessoryRequest(msg, bit): the host buys the accessory for a client in a
// shop, and answers.
void _supportPinataShopNetSyncPetShopHandleBuyAccessoryRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t available = 1;
  uint32_t tag = 0;
  uint32_t colour = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const actor = FindOwner(&id);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressFrom(tagPack, buffer, &tag, 0, kGameIdBits);
  const uint32_t colourBit = FirstEntryBits(tagPack) + kGameIdBits;
  live::netPackInst_s* const colourPack = net::netPackGetPinataColourPack();
  CompressFrom(colourPack, buffer, &colour, 0, colourBit);
  UnpackKey(buffer, &key, PackBits(colourPack) + colourBit);
  if (ShopOfKey(static_cast<int8_t>(key)) != kServiceCount) {
    const uint32_t bought = supportPinataShopNetSyncPetShop_meBuyAccessory(actor, static_cast<int32_t>(tag), colour, &available);
    _supportPinataShopNetSyncPetShopSendBuyAccessoryReply(key, bought, available);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82596FD8, _supportPinataShopNetSyncPetShopHandleBuyAccessoryRequest);

// supportPinataShopNetSyncPetShop_meBuyAccessory(actor, tag, colour, available): the accessory put on a pinata that is
// in the garden, at full health, not being treated, with a free slot, when the garden's budget allows it (stored at
// available). Returns the add message's result, 0 when nothing was added.
uint32_t supportPinataShopNetSyncPetShop_meBuyAccessory(avatar::avatarInst_s* actor, int32_t tag, uint32_t colour, uint32_t* available) {
  if (actor == nullptr || actor->deleteListNode.prevPtr != nullptr) {
    return 0;
  }
  if (!(avatar::avatarInstGetJuice(actor)->health == kFullHealth)) {
    return 0;
  }
  if (BodyFlags(actor)[kBodyFlagTreated] != 0) {
    return 0;
  }
  if (pinataactor::pinataactorAccessoryHasFreeSlot(actor) == 0) {
    return 0;
  }
  const uint32_t canBuy = garden::gardenBudgetGetCanBuyFromShop(tag);
  *available = canBuy;
  if (canBuy == 0) {
    return 0;
  }
  return supportPinataMsg_Send_AddColouredAccessory(actor, tag, colour);
}
DETIP_NATIVE(sub_82597140, supportPinataShopNetSyncPetShop_meBuyAccessory);

// _supportPinataShopNetSyncPetShopSendBuyAccessoryReply(key, bought, available): the host's answer to a purchase, with
// whether the garden had room when nothing was bought.
void _supportPinataShopNetSyncPetShopSendBuyAccessoryReply(uint32_t key, uint32_t bought, uint32_t available) {
  uint8_t* const buffer = GetDataBuffer(1);
  const uint32_t flag = bought != 0 ? 1u : 0u;
  live::netPackInst_s* const boolPack = net::netPackGetPinataBoolPack();
  CompressTo(boolPack, buffer, &flag, 0, 0);
  uint32_t bits = FirstEntryBits(boolPack);
  if (bought == 0) {
    bits += net::netPackPinataCompressBoolTo(buffer, available, bits);
  }
  SendToMember(static_cast<uint8_t>(key), kMsgBuyAccessoryReply, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825971E0, _supportPinataShopNetSyncPetShopSendBuyAccessoryReply);

// _supportPinataShopNetSyncPetShopHandleBuyAccessoryReply(msg, bit): the host's answer handed to the slot machine when
// the local player shops.
void _supportPinataShopNetSyncPetShopHandleBuyAccessoryReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t available = 1;
  uint32_t bought = 0;
  entitySceneControlPinataSlotMachineInst_s* const machine = reinterpret_cast<entitySceneControlPinataSlotMachineInst_s*>(supportPinataSceneGetSlotMachineController());
  if (LocalShop() == kServiceCount) {
    return;
  }
  uint8_t* const buffer = Unpack(msg, bit);
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &bought, 0);
  if (bought == 0) {
    net::netPackPinataCompressBoolFrom(buffer, &available, bits);
  }
  ReleaseDataBuffer(buffer);
  if (machine != nullptr) {
    entity::scenecontrol::entitySceneControlPinataSlotMachineHandleAccessoryReply(machine, kReplyBuy, static_cast<int32_t>(bought), static_cast<int32_t>(available));
  }
}
DETIP_NATIVE(sub_82597358, _supportPinataShopNetSyncPetShopHandleBuyAccessoryReply);

// supportPinataShopNetSyncPetShopSendSellAccessoryRequest(actor, tag, price): a client asks the host to sell a
// pinata's accessory.
void supportPinataShopNetSyncPetShopSendSellAccessoryRequest(avatar::avatarInst_s* actor, int32_t tag, int32_t price) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, actor, 0);
  uint32_t value = static_cast<uint32_t>(tag);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressTo(tagPack, buffer, &value, 0, kGameIdBits);
  value = static_cast<uint32_t>(price);
  const uint32_t priceBit = FirstEntryBits(tagPack) + kGameIdBits;
  live::netPackInst_s* const pricePack = net::netPackPinataGetValuePack();
  CompressTo(pricePack, buffer, &value, 0, priceBit);
  const uint32_t keyBit = PackBits(pricePack) + priceBit;
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, keyBit) + keyBit;
  SendToHost(kMsgSellAccessoryRequest, buffer, bits, nullptr, kChannelSell);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825974B0, supportPinataShopNetSyncPetShopSendSellAccessoryRequest);

// _supportPinataShopNetSyncPetShopHandleSellAccessoryRequest(msg, bit): the host takes the accessory off and pays the
// player, then answers. Retail quirk: for a player in no shop the receive buffer is not let go.
void _supportPinataShopNetSyncPetShopHandleSellAccessoryRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t tag = 0;
  uint32_t price = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const actor = FindOwner(&id);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressFrom(tagPack, buffer, &tag, 0, kGameIdBits);
  const uint32_t priceBit = FirstEntryBits(tagPack) + kGameIdBits;
  live::netPackInst_s* const pricePack = net::netPackPinataGetValuePack();
  CompressFrom(pricePack, buffer, &price, 0, priceBit);
  UnpackKey(buffer, &key, PackBits(pricePack) + priceBit);
  if (ShopOfKey(static_cast<int8_t>(key)) == kServiceCount) {
    return;
  }
  uint32_t sold = 0;
  if (actor != nullptr) {
    sold = supportPinataMsg_Send_RemoveAccessory(actor, static_cast<int32_t>(tag));
    if (sold != 0) {
      player::playerCreditsCredit(player::playerInstGetCurrentPlayer(), price);
    }
  }
  _supportPinataShopNetSyncPetShopSendSellAccessoryReply(key, sold);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825975F0, _supportPinataShopNetSyncPetShopHandleSellAccessoryRequest);

// _supportPinataShopNetSyncPetShopSendSellAccessoryReply(key, sold): the host's answer to a sale.
void _supportPinataShopNetSyncPetShopSendSellAccessoryReply(uint32_t key, uint32_t sold) {
  SendBoolReply(key, kMsgSellAccessoryReply, sold);
}
DETIP_NATIVE(sub_825977A0, _supportPinataShopNetSyncPetShopSendSellAccessoryReply);

// _supportPinataShopNetSyncPetShopHandleSellAccessoryReply(msg, bit): the host's answer to the local player's sale:
// the slot machine stops waiting, a sold accessory leaves the pinata here and the accessoriser, and the machine's
// abilities are set again. The guest's pinataactorAccessoryRemove takes a third argument (1 here) the native version
// has no use for.
void _supportPinataShopNetSyncPetShopHandleSellAccessoryReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t sold = 0;
  if (LocalShop() == kServiceCount) {
    return;
  }
  uint8_t* const buffer = Unpack(msg, bit);
  net::netPackPinataCompressBoolFrom(buffer, &sold, 0);
  ReleaseDataBuffer(buffer);
  entitySceneControlPinataSlotMachineInst_s* const machine = reinterpret_cast<entitySceneControlPinataSlotMachineInst_s*>(supportPinataSceneGetSlotMachineController());
  if (machine == nullptr || machine->awaitingHost == 0) {
    return;
  }
  *entity::entityAvatarPinataSlotMachineGetAwaitingHost(machine->machine) = 0;
  machine->awaitingHost = 0;
  if (sold != 0) {
    pinataactor::pinataactorAccessoryRemove(machine->dressed, machine->undoTag);
    ui::uiShopAccessoriser_s* const accessoriser = machine->accessoryShop;
    const int32_t tag = machine->undoTag;
    if (tag == accessoriser->soldTag) {
      accessoriser->soldTag = kAccessoriserNoTag;
      accessoriser->soldPos = kAccessoriserNoPos;
    } else {
      supportPinataMsg_Send_RemoveAccessory(ui::uiAccessoryAvatarViewerGetAvatar(accessoriser->viewer), tag);
    }
    ui::ShopAccessoriser__MeUpdateCounter(machine->accessoryShop, machine->dressed);
    entity::entityAvatarPinataSlotMachineInitAccessoryList(machine->machine);
  }
  entity::_entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine->machine, 1);
}
DETIP_NATIVE(sub_825978F8, _supportPinataShopNetSyncPetShopHandleSellAccessoryReply);

// supportPinataShopNetSyncPetShopSendSwapAccessoryRequest(actor, oldTag, newTag, price): a client asks the host to swap
// a pinata's accessory for another.
void supportPinataShopNetSyncPetShopSendSwapAccessoryRequest(avatar::avatarInst_s* actor, int32_t oldTag, int32_t newTag, uint32_t price) {
  uint8_t* const buffer = GetDataBuffer(1);
  AvatarTo(buffer, actor, 0);
  uint32_t value = static_cast<uint32_t>(oldTag);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressTo(tagPack, buffer, &value, 0, kGameIdBits);
  value = static_cast<uint32_t>(newTag);
  const uint32_t newBit = FirstEntryBits(tagPack) + kGameIdBits;
  CompressTo(tagPack, buffer, &value, 0, newBit);
  value = price;
  const uint32_t priceBit = FirstEntryBits(tagPack) + newBit;
  live::netPackInst_s* const pricePack = net::netPackPinataGetValuePack();
  CompressTo(pricePack, buffer, &value, 0, priceBit);
  const uint32_t keyBit = PackBits(pricePack) + priceBit;
  const uint32_t bits = net::netPackCommonCompressLocalSessionKeyTo(buffer, keyBit) + keyBit;
  SendToHost(kMsgSwapAccessoryRequest, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82597AA0, supportPinataShopNetSyncPetShopSendSwapAccessoryRequest);

// _supportPinataShopNetSyncPetShopHandleSwapAccessoryRequest(msg, bit): the host takes the old accessory off and asks
// the pinata to take the swap (message 498, its answer at +12); a swap made pays the player. Then it answers.
void _supportPinataShopNetSyncPetShopHandleSwapAccessoryRequest(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t oldTag = 0;
  uint32_t newTag = 0;
  uint32_t price = 0;
  uint8_t key = 0;
  obj::gameIdComplete_s id{};
  uint8_t* const buffer = Unpack(msg, bit);
  AvatarFrom(buffer, &id, 0);
  avatar::avatarInst_s* const actor = FindOwner(&id);
  live::netPackInst_s* const tagPack = net::netPackGetPinataTagPack();
  CompressFrom(tagPack, buffer, &oldTag, 0, kGameIdBits);
  const uint32_t newBit = FirstEntryBits(tagPack) + kGameIdBits;
  CompressFrom(tagPack, buffer, &newTag, 0, newBit);
  const uint32_t priceBit = FirstEntryBits(tagPack) + newBit;
  live::netPackInst_s* const pricePack = net::netPackPinataGetValuePack();
  CompressFrom(pricePack, buffer, &price, 0, priceBit);
  UnpackKey(buffer, &key, PackBits(pricePack) + priceBit);
  if (ShopOfKey(static_cast<int8_t>(key)) != kServiceCount) {
    uint32_t swapped = 0;
    if (actor != nullptr) {
      const uint32_t removed = supportPinataMsg_Send_RemoveAccessory(actor, static_cast<int32_t>(oldTag));
      // Retail quirk: the new tag is read but not put in the message.
      ShopMsgStorage storage;
      SwapAccessoryMsg_s* const swap = NewShopMsg<SwapAccessoryMsg_s>(storage, kMsgSwapAccessory);
      swap->swapped = 0;
      swap->unknown_08 = 0;
      SendMsg(actor, &swap->head);
      swapped = swap->swapped & removed;
      if (swapped != 0 && price != 0) {
        player::playerCreditsCredit(player::playerMainGetHost(), price);
      }
    }
    _supportPinataShopNetSyncPetShopSendSwapAccessoryReply(key, swapped);
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82597C08, _supportPinataShopNetSyncPetShopHandleSwapAccessoryRequest);

// _supportPinataShopNetSyncPetShopSendSwapAccessoryReply(key, swapped): the host's answer to a swap.
void _supportPinataShopNetSyncPetShopSendSwapAccessoryReply(uint32_t key, uint32_t swapped) {
  SendBoolReply(key, kMsgSwapAccessoryReply, swapped);
}
DETIP_NATIVE(sub_82597DF8, _supportPinataShopNetSyncPetShopSendSwapAccessoryReply);

// _supportPinataShopNetSyncPetShopHandleSwapAccessoryReply(msg, bit): the host's answer handed to the slot machine
// when the local player shops.
void _supportPinataShopNetSyncPetShopHandleSwapAccessoryReply(live::liveMsg_s* msg, uint32_t bit) {
  uint32_t swapped = 0;
  if (LocalShop() == kServiceCount) {
    return;
  }
  uint8_t* const buffer = Unpack(msg, bit);
  net::netPackPinataCompressBoolFrom(buffer, &swapped, 0);
  ReleaseDataBuffer(buffer);
  entitySceneControlPinataSlotMachineInst_s* const machine = reinterpret_cast<entitySceneControlPinataSlotMachineInst_s*>(supportPinataSceneGetSlotMachineController());
  if (machine != nullptr) {
    entity::scenecontrol::entitySceneControlPinataSlotMachineHandleAccessoryReply(machine, kReplySwap, static_cast<int32_t>(swapped), 1);
  }
}
DETIP_NATIVE(sub_82597F50, _supportPinataShopNetSyncPetShopHandleSwapAccessoryReply);

}  // namespace detip::native::support
