// support_pinata_shop, native: the shops' lists of the items a player bought or marked (one per shop), what happens to
// them when the shop is left (given to the garden, sold, or rolled back), placing a bought item, marking an item for
// sale or for a doctor's or tinker's callout, and the shopkeepers' icons.

#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/actor/actor_strategy_types.h"
#include "game/avatar/avatar_message_support.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/generator2/generator2_types.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_shop_support.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

// The lists' growth by shop (the guest's 9 words at 0x82BA471C).
constexpr int32_t kListBlocks[kShopCount] = {50, 2, 8, 2, 2, 16, 16, 2, 8};

// The juice's flags (+460) and owner (+28): a sale, a callout or a hold, and the owners that take a mark.
constexpr uint32_t kJuiceForSale = 0x00200000;
constexpr uint32_t kJuiceHeld = 0x04;

// The garden's budget record range a removed pinata gives back (0x82161CA0).
constexpr float kBudgetRangeReset = 129600.0f;

// A helper's strategy that has a callout going.
constexpr uint32_t kStrategyDoctorCallout = 1087;
constexpr uint32_t kStrategyTinker = 1220;

// The tag classes the shops treat apart.
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassAnimalOther = 2;
constexpr int32_t kClassHome = 9;
constexpr int32_t kClassPlant = 13;
constexpr int32_t kClassTree = 18;
constexpr int32_t kClassHouseBlock = 19;
constexpr int32_t kClassObject = 24;
constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassTrap = 43;

constexpr uint32_t kMsgCanBePlaced = 479;
constexpr uint32_t kMsgCalloutCancelled = 604;
constexpr uint32_t kMsgHomeBought = 675;
constexpr uint32_t kMsgSendToTinker = 677;
constexpr uint32_t kMsgSendToDoctor = 678;
constexpr uint32_t kMsgSetMarkedForSale = 679;

constexpr uint32_t kAbilityForSale = 10;
constexpr uint32_t kPropertiesForSale = 0xE0;  // the callout properties that mark the item for sale too
constexpr uint32_t kPropertiesDoctor = 16;
constexpr uint32_t kPropertiesTinker = 224;

constexpr int32_t kTagUnusable = 681;
constexpr int32_t kClassUnusable = 25;
constexpr int32_t kTagHeldBack = 246;
constexpr uint32_t kStatHeldBack = 9217;

constexpr uint32_t kSeedHoleType = 72;  // the seed hole's object tag
constexpr uint32_t kPositionBits = 64;

// The shopkeepers' icon names by shop.
constexpr const char* kShopKeeperIcons[kShopCount] = {
    "aid_texture_pinata_ui_characters_generalstore",  // 0x8213F470
    "aid_texture_pinata_ui_characters_postwoman",     // 0x8213F4C8
    "aid_texture_pinata_ui_characters_doctor",        // 0x8213F4A0
    "aid_texture_pinata_ui_characters_tavern",        // 0x8213F4F4
    "aid_texture_pinata_ui_characters_builder",       // 0x8213F51C
    "aid_texture_pinata_ui_characters_petshop",       // 0x8213F548
    "aid_texture_pinata_ui_characters_tinker",        // 0x8213F574
    "aid_texture_pinata_ui_characters_hunter",        // 0x8213F59C
    "aid_texture_pinata_ui_characters_langston",      // 0x8213F5C4
};
constexpr uint32_t kIconNameSize = 128;

// The message 479 asks of an item before it is placed: whether it can be placed in the scene (+8 answers).
struct CanBePlacedMsg_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  int32_t canBePlaced;  // +8
  uint32_t unknown_0C;
  uint32_t unknown_10;
  Ptr<app::appScene_s> scene;  // +20
  uint32_t unknown_18;
  uint32_t unknown_1C;
  uint32_t unknown_20;
  uint32_t unknown_24;
};

// The message 677 the tinker takes: the item (+4) and its user (+8).
struct SendToTinkerMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t user;
};

int32_t TagClass(int32_t tag) {
  return supportPinataTagClassify(tag);
}

// The garden of an avatar's scene.
garden::gardenMain_s* AvatarGarden(const avatar::avatarInst_s* avatar) {
  return avatar->scene->game->garden.get();
}

// Whether the juice of an avatar takes a mark: it exists and its owner is 0 or 3. Retail quirk: the flags were read
// before this null test, through guest address 0 for no juice.
bool JuiceIdle(const pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr) {
    return false;
  }
  return juice->owner == 0 || juice->owner == 3;
}

// The controller a scene's control list link belongs to.
scene::sceneControlObjInst_s* ControllerOfLink(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
}

// The message every list item gets when it is given to the garden, by its tag class.
void GiveItemToGarden(supportPinataShopItem_s* item, avatar::avatarInst_s* inst) {
  switch (inst->_pinata.tagClass) {
    case kClassAnimal:
      ui::uiGameAvatarNewResident(inst, 2);
      break;
    case kClassHome: {
      ShopMsgAvatar_s msg;
      MsgInit(&msg, kMsgHomeBought);
      msg.avatar = inst;
      for (ds::dsLinkedListNode_s* node = inst->scene->control.sentinel.nextPtr; node != nullptr;) {
        scene::sceneControlObjInst_s* other = ControllerOfLink(node);
        node = node->nextPtr;
        SendMsg(&other->objInstance, &msg.head);
      }
      ui::uiSystemMessageHandler(&msg);
      break;
    }
    case kClassPlant:
    case kClassTree:
    case kClassObject: {
      ml::mlVec pos;
      ml::mlRot_s rot;
      avatar::avatarPosGet(inst, &pos);
      avatar::avatarRotGetPYR(item->avatar, &rot);
      pinataobj::pinataobjPlaceHere(item->avatar, &pos, &rot);
      break;
    }
    case kClassHouseBlock: {
      ml::mlVec pos;
      float radius;
      ml::mlRot_s rot;
      supportPinataMsg_Send_HouseBlockBought(inst);
      supportPinataAvatarGetInteractPosAndRadius(item->avatar, &pos, &radius, 1);
      avatar::avatarRotGetPYR(item->avatar, &rot);
      pinataobj::pinataobjPlaceHere(item->avatar, &pos, &rot);
      break;
    }
    case kClassTrap:
      supportPinataMsg_Send_TrapBought(inst);
      break;
    default:
      break;
  }
}

// The sale ability follows a callout that marks for sale: modified on the avatar, and on its action unless the shop
// runs only on this box.
void SetCalloutSaleAbility(avatar::avatarInst_s* avatar, uint32_t properties, uint32_t on) {
  if ((properties & kPropertiesForSale) == 0) {
    return;
  }
  supportPinataMsg_Send_AbilityModify(avatar, kAbilityForSale, on);
  live::liveSessionInst_s* session = live::liveSessionsGetInstance(kSessionKeyCurrent);
  if (session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionGetShopLocal(session) == 0) {
    return;
  }
  action::actionNetSyncSendAbility(avatar, kAbilityForSale, on);
}

// The tag an avatar is bought as and its class: an unusable tag counts as tag 681 of class 25.
struct BoughtTag {
  int32_t tag;
  int32_t tagClass;
};

BoughtTag BoughtTagOf(avatar::avatarInst_s* avatar) {
  const int32_t tag = ui::uiGameShopTinkerGetTinkeredTag(avatar);
  if (supportPinataTagIsUsable(tag) == 0) {
    return {kTagUnusable, kClassUnusable};
  }
  return {tag, TagClass(tag)};
}

// A shop's item at the end of its list.
supportPinataShopItem_s* LastItem(const ds::dsList2_s& list) {
  return reinterpret_cast<supportPinataShopItem_s*>(list.top.get() - list.blockSize);
}

}  // namespace

// The services' statics (0x83DC1F70 on), made on first use.
supportPinataServiceWorkspace_s* supportPinataServiceGetWorkspace() {
  // Cleared, as the guest's statics are in the image: the keys are set when a garden is set up.
  static supportPinataServiceWorkspace_s* const workspace = New<supportPinataServiceWorkspace_s>();
  return workspace;
}

// supportPinataShopInit(): the shops' lists built once, then all emptied.
void supportPinataShopInit() {
  supportPinataServiceWorkspace_s* workspace = Workspace();
  if (workspace->listsBuilt == 0) {
    for (uint32_t shop = 0; shop < kShopCount; ++shop) {
      ds::dsList2ConstructX(&workspace->lists[shop], static_cast<int32_t>(sizeof(supportPinataShopItem_s)), kListBlocks[shop], 0);
    }
    workspace->listsBuilt = 1;
  }
  for (uint32_t shop = 0; shop < kShopCount; ++shop) {
    ResetServiceList(shop);
  }
}
DETIP_NATIVE(sub_8259C9E8, supportPinataShopInit);

// supportPinataShopPushItemOnList(avatar, data, service, limited): an item added to a shop's list unless the list is
// full (10 seeds when limited, else 50) or already holds it. Returns whether it was added.
uint32_t supportPinataShopPushItemOnList(avatar::avatarInst_s* avatar, int32_t data, uint32_t service, uint32_t limited) {
  uint32_t limit = static_cast<int32_t>(avatar->_pinata.tagClass) == kClassSeed ? 10u : 50u;
  if (limited == 0) {
    limit = 50;
  }
  ds::dsList2_s& list = List(service);
  if (!(static_cast<uint32_t>(list.listSize) < limit)) {
    return 0;
  }
  for (supportPinataShopItem_s* item = ItemsBegin(list); item < ItemsEnd(list); ++item) {
    if (item->avatar == avatar) {
      return 0;
    }
  }
  if (list.top == list.max) {
    ds::meRealloc(&list, list.allocSize);
  }
  supportPinataShopItem_s* top = ItemsEnd(list);
  list.listSize = static_cast<uint16_t>(list.listSize + 1u);
  list.top = list.top.get() + list.blockSize;
  top->avatar = avatar;
  top->data = data;
  return 1;
}
DETIP_NATIVE(sub_8259CAD8, supportPinataShopPushItemOnList);

// supportPinataShopPopItemFromList(item, service): the last item of a shop's list taken off, copied to item when it is
// given. Returns whether there was one.
uint32_t supportPinataShopPopItemFromList(supportPinataShopItem_s* item, uint32_t service) {
  ds::dsList2_s& list = List(service);
  const uint32_t count = list.listSize;
  if (count == 0) {
    return 0;
  }
  const supportPinataShopItem_s* last = LastItem(list);
  if (item != nullptr) {
    avatar::avatarInst_s* avatar = last->avatar;
    const int32_t data = last->data;
    item->avatar = avatar;
    item->data = data;
  }
  ds::dsList2RemoveBlock(&list, list.base.get() + static_cast<uint32_t>(list.blockSize) * (count - 1u));
  return 1;
}
DETIP_NATIVE(sub_8259CBB8, supportPinataShopPopItemFromList);

// supportPinataShopDeleteItemFromList(avatar, data, service): an avatar's item taken out of a shop's list, its data
// copied to data when that is given. Returns whether it was there.
uint32_t supportPinataShopDeleteItemFromList(avatar::avatarInst_s* avatar, int32_t* data, uint32_t service) {
  ds::dsList2_s& list = List(service);
  uint32_t index = 0;
  supportPinataShopItem_s* item = ItemsBegin(list);
  supportPinataShopItem_s* const top = ItemsEnd(list);
  for (; item < top; ++item, ++index) {
    if (avatar == item->avatar) {
      break;
    }
  }
  if (!(item < top)) {
    return 0;
  }
  if (data != nullptr) {
    *data = item->data;
  }
  const uint32_t blockSize = list.blockSize;
  uint8_t* block = list.base.get() + blockSize * index;
  uint8_t* last = list.top.get() - blockSize;
  if (block < last) {
    std::memmove(block, block + blockSize, static_cast<size_t>(last - block));
  }
  const uint32_t count = list.listSize;
  uint8_t* newTop = list.top.get() - list.blockSize;
  list.listSize = static_cast<uint16_t>(count - 1u);
  list.top = newTop;
  return 1;
}
DETIP_NATIVE(sub_8259CC58, supportPinataShopDeleteItemFromList);

// supportPinataShopDeleteItemsOnListFromGarden(service): every item of a shop's list taken out of the garden: a pinata
// gives back its budget record's range and its sale mark, and an item still in the scene is removed from it. The list
// empties.
void supportPinataShopDeleteItemsOnListFromGarden(uint32_t service) {
  ds::dsList2_s& list = List(service);
  supportPinataShopItem_s* const top = ItemsEnd(list);
  for (supportPinataShopItem_s* item = ItemsBegin(list); item < top; ++item) {
    avatar::avatarInst_s* avatar = item->avatar;
    if (TagClass(avatar->_pinata.tag) == 0) {
      const int32_t tag = avatar->_pinata.tag;
      generator2::generator2ActiveList_s* records = avatar->scene->game->generator->activeList.get();
      // The class is asked again (the original leaves the records and the tag in its argument registers).
      if (TagClass(tag) == 0) {
        generator2::generator2ActivationData_s* record = &records->activeData[tags::SpeciesOf(tag)];
        if (record != nullptr && record->isUsable != 0) {
          record->soldPenaltyTimer = kBudgetRangeReset;
        }
      }
      pinataactor::PinataActorOf(item->avatar)->shouldGeneratorSaveDetails = 0;
    }
    avatar::avatarInst_s* inst = item->avatar;
    if (!avatar::IsBeingDeleted(inst)) {
      scene::meRecursiveRemove(inst->tickTreeNode.childPtr, inst);
      scene::meRemoveInst(inst);
    }
  }
  ResetServiceList(service);
}
DETIP_NATIVE(sub_8259CD40, supportPinataShopDeleteItemsOnListFromGarden);

// supportPinataShopGiveItemsOnListToGarden(give, service, user): a shop's items handed over as the shop is left: the
// doctor's go to the doctor, the tinker's to the tinker (for user), the post office's are owned and its traps bought;
// any other shop's are owned and either given to the garden (each by its kind) or unmarked, and a host sends the owner
// change. The list empties.
void supportPinataShopGiveItemsOnListToGarden(uint32_t give, uint32_t service, uint32_t user) {
  if (service == kServiceDoctor) {
    while (List(kServiceDoctor).listSize != 0) {
      supportPinataShopItem_s item;
      supportPinataShopPopItemFromList(&item, kServiceDoctor);
      ShopMsgAvatar_s msg;
      MsgInit(&msg, kMsgSendToDoctor);
      msg.avatar = item.avatar;
      scene::sceneControl_s* control = garden::gardenMainGetDoctorController(AvatarGarden(item.avatar));
      if (control != nullptr) {
        SendMsg(&control->objInstance, &msg.head);
      }
    }
  } else if (service == kServiceTinker) {
    while (List(kServiceTinker).listSize != 0) {
      supportPinataShopItem_s item;
      supportPinataShopPopItemFromList(&item, kServiceTinker);
      SendToTinkerMsg_s msg;
      MsgInit(&msg, kMsgSendToTinker);
      msg.user = user;
      msg.avatar = item.avatar;
      SendMsg(&garden::gardenMainGetTinkerController(AvatarGarden(item.avatar))->objInstance, &msg.head);
    }
  } else if (service == kServicePostOffice) {
    const ds::dsList2_s& list = List(kServicePostOffice);
    supportPinataShopItem_s* const top = ItemsEnd(list);
    for (supportPinataShopItem_s* item = ItemsBegin(list); item < top; ++item) {
      supportPinataMsg_Send_SetOwner(item->avatar, 0);
      avatar::avatarInst_s* inst = item->avatar;
      if (static_cast<int32_t>(inst->_pinata.tagClass) == kClassTrap) {
        supportPinataMsg_Send_TrapBought(inst);
      }
    }
  } else {
    uint8_t* buffer = nullptr;
    uint32_t bits = 0;
    if (IsHosting()) {
      buffer = GetDataBuffer(1);
      const uint32_t userBits = PackBits(net::netPackPinataGetValuePack());
      bits = net::netPackPinataCompressBoolTo(buffer, give, userBits) + userBits;
    }
    Workspace()->givingToGarden = 1;
    const ds::dsList2_s& list = List(service);
    const uint32_t count = ItemCount(list);
    supportPinataShopItem_s* const top = ItemsEnd(list);
    for (supportPinataShopItem_s* item = ItemsBegin(list); item < top; ++item) {
      if (IsHosting()) {
        AvatarTo(buffer, item->avatar, bits, 1);
        bits += kGameIdBits;
      }
      supportPinataMsg_Send_SetOwner(item->avatar, 0);
      avatar::avatarInst_s* inst = item->avatar;
      if (give == 0) {
        ShopMsgWords_s msg;
        MsgInit(&msg, kMsgSetMarkedForSale);
        msg.arg[0] = 0;
        SendMsg(inst, &msg.head);
      } else {
        GiveItemToGarden(item, inst);
      }
    }
    Workspace()->givingToGarden = 0;
    if (IsHosting()) {
      CompressTo(net::netPackPinataGetValuePack(), buffer, &count, 0, 0);
      pinatajuice::pinatajuiceNetSyncSendBatchOwnerChangeToGarden(buffer, bits);
      ReleaseDataBuffer(buffer);
    }
  }
  ResetServiceList(service);
}
DETIP_NATIVE(sub_8259CE38, supportPinataShopGiveItemsOnListToGarden);

// supportPinataShop_mePackShopState(buffer): the post office's state packed: whether the local player is in the first
// trap garden, the trap limit, and each item's tag, position and rotation, with the item count at bit 0. Returns the
// bits.
uint32_t supportPinataShop_mePackShopState(uint8_t* buffer) {
  live::netPackInst_s* countPack = net::netPackGetPinataRequirementsPack();
  live::netPackInst_s* boolPack = net::netPackGetPinataBoolPack();
  live::netPackInst_s* tagPack = net::netPackGetPinataTagPack();
  live::netPackInst_s* positionPack = net::mlNetGetPosXZPack();
  const uint32_t countBits = PackBits(countPack);
  uint32_t value = supportPinataService_meGetLocalSlot() == kServiceTrapFirst ? 1u : 0u;
  CompressTo(boolPack, buffer, &value, 0, countBits);
  uint32_t bits = FirstEntryBits(boolPack) + countBits;
  value = traps::trapsManagerGetMaxTraps();
  CompressTo(countPack, buffer, &value, 0, bits);
  bits += PackBits(countPack);
  const ds::dsList2_s& list = List(kServicePostOffice);
  const uint32_t count = ItemCount(list);
  supportPinataShopItem_s* const top = ItemsEnd(list);
  for (supportPinataShopItem_s* item = ItemsBegin(list); item < top; ++item) {
    ml::mlVec pos;
    ml::mlRot_s rot;
    avatar::avatarPosGet(item->avatar, &pos);
    avatar::avatarRotGetPYR(item->avatar, &rot);
    value = static_cast<uint32_t>(item->avatar->_pinata.tag);
    CompressTo(tagPack, buffer, &value, 0, bits);
    bits += FirstEntryBits(tagPack);
    CompressTo(positionPack, buffer, &pos.x, 0, bits);
    CompressTo(positionPack, buffer, &pos.z, 1, bits);
    bits += kPositionBits;
    bits += ml::mlNetRotCompressTo(buffer, &rot, bits);
  }
  value = count;
  CompressTo(countPack, buffer, &value, 0, 0);
  return bits;
}
DETIP_NATIVE(sub_8259D2E8, supportPinataShop_mePackShopState);

// supportPinataShopPlaceItem(marker, avatar, pos, rot, service, ask, data): a bought item placed in the garden (asked
// first whether it can be when ask is set), its assets loaded for it, put on the shop's list, and a seed hole the
// marker's tool points at given it. Returns the placed instance, null when none was placed.
avatar::avatarInst_s* supportPinataShopPlaceItem(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar, const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, uint32_t service, uint32_t ask, int32_t data) {
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  if (ask != 0) {
    CanBePlacedMsg_s msg;
    MsgInit(&msg, kMsgCanBePlaced);
    msg.scene = scene;
    msg.unknown_04 = 0;
    msg.canBePlaced = 1;
    msg.unknown_0C = 1;
    msg.unknown_10 = 0;
    msg.unknown_18 = 0;
    msg.unknown_1C = 0;
    msg.unknown_20 = 0;
    msg.unknown_24 = 1;
    SendMsg(avatar, &msg.head);
    if (msg.canBePlaced == 0) {
      return nullptr;
    }
  }
  char statsName[kIconNameSize];
  uint8_t statsAid[asset::kAidSize];
  asset::assetDbPackageManagerLoadUnit_s loadUnit;
  stats::statsCommonGetStatsAidFromTag(avatar->_pinata.tag, statsName);
  asset::statsCommonGetStatsAidFromTag(statsName, statsAid);
  asset::assetDbPackageManagerInitLoadUnit(&loadUnit);
  asset::assetDbPackageManagerLoadBundlesX(statsAid, &loadUnit, 1, 0);
  avatar::avatarInst_s* inst = supportPinataAvatarPlace(avatar, pos);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&loadUnit);
  if (inst == nullptr) {
    return nullptr;
  }
  supportPinataShopPushItemOnList(inst, data, service, 1);
  avatar::avatarInst_s* target = cursor::cursorDisplayGetAvatar(cursor::cursorInstGetDisplay(cursor::cursorMarkerGetCursor(marker)));
  if (target != nullptr && static_cast<int32_t>(target->objectInstance.tag) == static_cast<int32_t>(kSeedHoleType)) {
    entity::entityAvatarPinataSeedInst_s* const seed = entity::SeedOf(inst);  // a seed placed in a seed hole
    seed->seedHole = target;
    seed->wasPlantedInASeedHole = 1;
    entity::entityAvatarPinataSeedHoleSetShopSeed(target, inst);
  }
  return inst;
}
DETIP_NATIVE(sub_8259D458, supportPinataShopPlaceItem);

// supportPinataShopSetMarkedForSale(avatar, marked): an item marked or unmarked for sale when that changes it; the
// host tells the session.
void supportPinataShopSetMarkedForSale(avatar::avatarInst_s* avatar, uint32_t marked) {
  const uint32_t current = (avatar::avatarInstGetJuice(avatar)->props >> 21) & 1u;
  if (static_cast<int32_t>(marked) == static_cast<int32_t>(current)) {
    return;
  }
  ShopMsgWords_s msg;
  MsgInit(&msg, kMsgSetMarkedForSale);
  msg.arg[0] = marked;
  SendMsg(avatar, &msg.head);
  if (live::liveSessionInstIsHosting(0) == 0) {
    return;
  }
  supportPinataShopNetSyncSendSetMarkedForSale(avatar, marked);
}
DETIP_NATIVE(sub_8259D5A0, supportPinataShopSetMarkedForSale);

// supportPinataShopCanItemReallyBeMarkedForSale(avatar): whether an item may be sold: its juice has no sale, callout or
// hold flag and is idle, it can be interacted with, it stands in the main garden and is not removed, its tag is not
// held back, and it is not the tag the player's stat 9217 keeps.
uint32_t supportPinataShopCanItemReallyBeMarkedForSale(avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
  const uint32_t flags = juice->props;
  if ((flags & 0x20u) != 0 || (flags & 0x40u) != 0 || (flags & 0x80u) != 0 || (flags & 0x10u) != 0 || (flags & 0x04u) != 0) {
    return 0;
  }
  if (!JuiceIdle(juice) || pinataobj::pinataobjGetInteractionPossible(avatar) == 0) {
    return 0;
  }
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr || avatar::IsBeingDeleted(avatar) || supportSceneIsThisASubGardenScene(scene) != 0) {
    return 0;
  }
  const int32_t tag = avatar->_pinata.tag;
  if (supportPinataScriptStoryPreventsTag(tag, scene) != 0) {
    return 0;
  }
  if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHeldBack, player::playerInstGetCurrentPlayer()) != 0 && tag == kTagHeldBack) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8259D630, supportPinataShopCanItemReallyBeMarkedForSale);

// supportPinataShopCanItemReallyBeMarkedForCallout(avatar, service): whether an item may be marked for a callout: its
// juice has no callout or hold flag and is idle, it can be interacted with, and at the doctor an animal must be one the
// doctor may heal (its resident flag set, when it has a body).
int32_t supportPinataShopCanItemReallyBeMarkedForCallout(avatar::avatarInst_s* avatar, uint32_t service) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(avatar);
  const uint32_t flags = juice->props;
  if ((flags & kJuiceForSale) != 0 || (flags & kJuiceHeld) != 0) {
    return 0;
  }
  if (!JuiceIdle(juice) || pinataobj::pinataobjGetInteractionPossible(avatar) == 0) {
    return 0;
  }
  if (service == kServiceDoctor) {
    const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
    if (tagClass == kClassAnimal || tagClass == kClassAnimalOther) {
      const uint8_t* resident = avatar::avatarInstGetResidentFlag(avatar);
      if (resident != nullptr && *resident == 0) {
        return 0;
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8259D778, supportPinataShopCanItemReallyBeMarkedForCallout);

// supportPinataShopMarkAvatarForCallout(avatar, properties): the callout's properties set on the avatar's juice; one
// that sells it takes its sale ability away.
void supportPinataShopMarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t properties) {
  pinatajuice::pinatajuiceSetProperties(avatar::avatarInstGetJuice(avatar), properties);
  SetCalloutSaleAbility(avatar, properties, 0);
}
DETIP_NATIVE(sub_8259D850, supportPinataShopMarkAvatarForCallout);

// supportPinataShopUnmarkAvatarForCallout(avatar, properties): the callout's properties cleared; one that sold it gives
// the sale ability back.
void supportPinataShopUnmarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t properties) {
  pinatajuice::pinatajuiceClearProperties(avatar::avatarInstGetJuice(avatar), properties);
  SetCalloutSaleAbility(avatar, properties, 1);
}
DETIP_NATIVE(sub_8259D900, supportPinataShopUnmarkAvatarForCallout);

// supportPinataShopUnmarkAllCallout(key, service): every item of the doctor's or the tinker's list unmarked, and the
// list emptied.
void supportPinataShopUnmarkAllCallout([[maybe_unused]] uint32_t key, uint32_t service) {
  uint32_t properties = 0;
  if (service == kServiceDoctor) {
    properties = kPropertiesDoctor;
  } else if (service == kServiceTinker) {
    properties = kPropertiesTinker;
  }
  const ds::dsList2_s& list = List(service);
  supportPinataShopItem_s* const top = ItemsEnd(list);
  for (supportPinataShopItem_s* item = ItemsBegin(list); item < top; ++item) {
    supportPinataShopUnmarkAvatarForCallout(item->avatar, properties);
  }
  ResetServiceList(service);
}
DETIP_NATIVE(sub_8259D9B0, supportPinataShopUnmarkAllCallout);

// supportPinataShopUnMarkItemForDoctorOrTinkerWhileNotInShop(marker, avatar, service): an item the doctor or the
// tinker was to take unmarked from outside the shop, unless its callout can no longer be cancelled; a client asks the
// host.
void supportPinataShopUnMarkItemForDoctorOrTinkerWhileNotInShop(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t service) {
  if (IsClient()) {
    supportPinataShopNetSyncRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(avatar, service);
    return;
  }
  if (service == kServiceDoctor) {
    scene::sceneControl_s* control = garden::gardenMainGetDoctorController(AvatarGarden(avatar));
    avatar::avatarInst_s* inst = control != nullptr ? entity::scenecontrol::entitySceneControlPinataDoctorGetActor(control) : nullptr;
    if (inst != nullptr && ActorOf(inst)->strategy->strategyId == kStrategyDoctorCallout && supportPinataMsg_Send_QueryCanCancelCallout(inst, avatar) == 0) {
      return;
    }
  } else if (service == kServiceTinker) {
    avatar::avatarInst_s* inst = entity::scenecontrol::entitySceneControlPinataTinkerGetActor(garden::gardenMainGetTinkerController(AvatarGarden(avatar)));
    if (ActorOf(inst)->strategy->strategyId == kStrategyTinker && supportPinataMsg_Send_QueryCanCancelCallout(inst, avatar) == 0) {
      return;
    }
  } else {
    return;
  }
  cursor::cursorMarkerShopUnMarkItemForDoctorOrTinker(marker, avatar, 0);
  if (service == kServiceDoctor) {
    entity::scenecontrol::entitySceneControlDoctorRemoveFromHealList(avatar);
    return;
  }
  if (service != kServiceTinker) {
    return;
  }
  scene::sceneControl_s* tinker = garden::gardenMainGetTinkerController(AvatarGarden(avatar));
  const actor::actorStrategyInst_s* strategy = ActorOf(entity::scenecontrol::entitySceneControlPinataTinkerGetActor(tinker))->strategy;
  entity::scenecontrol::entitySceneControlPinataTinker_meRemoveFromTinkerList(reinterpret_cast<entity::scenecontrol::entitySceneControlPinataTinkerInst_s*>(tinker), avatar);
  if (strategy->strategyId != kStrategyTinker) {
    return;
  }
  ShopMsgAvatar_s msg;
  MsgInit(&msg, kMsgCalloutCancelled);
  msg.avatar = avatar;
  SendMsg(entity::scenecontrol::entitySceneControlPinataTinkerGetActor(tinker), &msg.head);
}
DETIP_NATIVE(sub_8259DA38, supportPinataShopUnMarkItemForDoctorOrTinkerWhileNotInShop);

// supportPinataShopGetShopKeeperIconAid(shop, aid): the asset id of a shopkeeper's icon.
void supportPinataShopGetShopKeeperIconAid(uint32_t shop, uint8_t* aid) {
  if (shop > kShopCount - 1) {
    return;
  }
  char name[kIconNameSize];
  libcmt::strncpy_s(name, kIconNameSize, kShopKeeperIcons[shop], kIconNameSize - 1);
  asset::statsCommonGetStatsAidFromTag(name, aid);
}
DETIP_NATIVE(sub_8259DB88, supportPinataShopGetShopKeeperIconAid);

// supportPinataShop_meSplitListValue(service, half, rest): the data (prices) of a shop's list summed in two parts: half
// of each, truncated, and the rest. A negative value goes whole to the rest.
void supportPinataShop_meSplitListValue(uint32_t service, int32_t* half, int32_t* rest) {
  *half = 0;
  const ds::dsList2_s& list = List(service);
  supportPinataShopItem_s* const begin = ItemsBegin(list);
  supportPinataShopItem_s* const top = ItemsEnd(list);
  *rest = 0;
  if (!(begin < top)) {
    return;
  }
  int32_t halves = 0;
  int32_t rests = 0;
  for (supportPinataShopItem_s* item = begin; item < top; ++item) {
    const int32_t value = item->data;
    int32_t part = 0;
    int32_t remainder = value;
    if (value >= 0) {
      const float scaled = static_cast<float>(value) * 0.5f;
      part = ml::fpu::ConvertToInt32TowardZero(scaled);
      remainder = value - part;
    }
    halves += part;
    rests += remainder;
  }
  *half = halves;
  *rest = rests;
}
DETIP_NATIVE(sub_8259DD18, supportPinataShop_meSplitListValue);

// supportPinataShop_meClearPlayersList(scene, key): the shop the player of key uses has its list emptied, the local
// cursor's marker of the scene letting its items go first.
void supportPinataShop_meClearPlayersList(app::appScene_s* scene, uint32_t key) {
  const uint32_t shop = ShopOfKey(static_cast<int8_t>(key));
  if (static_cast<int32_t>(shop) >= static_cast<int32_t>(kServiceCount)) {
    return;
  }
  cursor::cursorInst_s* cursor = LocalCursor(scene);
  if (cursor != nullptr) {
    cursor::cursorMarkerShopUnBillAll(cursor::cursorInstGetMarker(cursor));
  }
  ResetServiceList(shop);
}
DETIP_NATIVE(sub_8259DDC0, supportPinataShop_meClearPlayersList);

// supportPinataShop_meIsTagAvailableWithList(service, avatar): whether the garden budget has room for an avatar's tag
// with the items of a shop's list counted in: each item that changes its class is added to the budget for the test
// and taken out again after. An item that does not fit makes it 0 at once.
int32_t supportPinataShop_meIsTagAvailableWithList(uint32_t service, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kMaxAdded = 64;  // the original's frame holds 64 of each
  int32_t classes[kMaxAdded];
  int32_t tags[kMaxAdded];
  uint32_t added = 0;
  int32_t available = 0;
  bool fits = true;
  const ds::dsList2_s& list = List(service);
  supportPinataShopItem_s* const top = ItemsEnd(list);
  for (supportPinataShopItem_s* item = ItemsBegin(list); item < top; ++item) {
    avatar::avatarInst_s* inst = item->avatar;
    const BoughtTag bought = BoughtTagOf(inst);
    if (bought.tagClass == TagClass(inst->_pinata.tag)) {
      continue;
    }
    if (garden::gardenBudgetGetIsTagAvailable(bought.tag, bought.tagClass) == 0) {
      fits = false;
      break;
    }
    garden::gardenBudgetAddTag(bought.tag, bought.tagClass);
    tags[added] = bought.tag;
    classes[added] = bought.tagClass;
    ++added;
  }
  if (fits) {
    const BoughtTag bought = BoughtTagOf(avatar);
    available = garden::gardenBudgetGetIsTagAvailable(bought.tag, bought.tagClass);
  }
  for (uint32_t index = 0; index < added; ++index) {
    garden::gardenBudgetRemoveTag(tags[index], classes[index]);
  }
  return available;
}
DETIP_NATIVE(sub_8259DE78, supportPinataShop_meIsTagAvailableWithList);

// The session key of each service's player (g_pinataGiftSlotKeys) as bytes. Native only.
int8_t* supportPinataServiceGetSlotKeys() {
  return reinterpret_cast<int8_t*>(supportPinataServiceGetWorkspace()->slotKeys);
}

}  // namespace detip::native::support

namespace detip::native::garden {

// The services' slot keys as the garden names them, the players' keys. Native only.
uint8_t* gardenMainGetPlayerKeys() {
  return support::supportPinataServiceGetWorkspace()->slotKeys;
}

// The same keys as the garden's settings and as the live module's player slots.
const uint8_t* gardenMainGetSettings() {
  return support::supportPinataServiceGetWorkspace()->slotKeys;
}

}  // namespace detip::native::garden

namespace detip::native::player {

const int8_t* playerMainGetKeys() {
  return support::supportPinataServiceGetSlotKeys();
}

}  // namespace detip::native::player

namespace detip::native::live {

const int8_t* liveGetPlayerSlotKeys() {
  return support::supportPinataServiceGetSlotKeys();
}

}  // namespace detip::native::live

namespace detip::native::scene {

// The doctor service's key in the services' slot keys (0x83DC1F72): 254 while the doctor shortcut is on offer, else
// the player it serves (-1 for none).
uint8_t* sceneShopGetDoctorService() {
  return &support::supportPinataServiceGetWorkspace()->slotKeys[support::kServiceDoctor];
}

}  // namespace detip::native::scene
