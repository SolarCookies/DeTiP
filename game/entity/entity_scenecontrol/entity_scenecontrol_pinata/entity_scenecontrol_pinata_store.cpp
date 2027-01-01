// entity_scenecontrol_pinata_store, native: the pinata store scene controller: its slots of packed pinatas, the
// avatars put on sale, packing and unpacking, the egg made of four parts, and the store's live messages between the
// host and its clients.
//
// The store's net sync create and update functions (the class table's create set, the update send and handle and the
// purchase messages) are stage 1 entity_scenecontrol_pinata_statusbar.cpp's; they are declared in the group's pending
// header.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_waiting.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"
#include "game/tags/tags_raw.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"
#include "platform/platform_log.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataStoreInst_s;
using Slot = entitySceneControlPinataStoreSlot_s;
using Item = entitySceneControlPinataStoreItem_s;
using AvatarEntry = Ptr<avatar::avatarInst_s>;

constexpr int8_t kStateClosed = -2;

// The store full message's timer (0x83A5898C): seconds until the store full message may show again.
float& StoreFullTimer() {
  static float timer = 0.0f;
  return timer;
}

// The garden of the scene with app scene id 1 (the garden), read through address 0 by the original when there is
// none.
garden::gardenMain_s* ActiveSceneGarden() {
  return SceneGarden(app::appSceneGetSceneById(1));
}

// The store of a garden (its +0x4BE0).
Inst* StoreOf(const garden::gardenMain_s* garden) {
  return static_cast<Inst*>(garden::gardenMainGetStore(garden));
}

// The slot and the item of an index pair.
Slot* SlotAt(Inst* store, uint32_t slot) {
  return reinterpret_cast<Slot*>(store->slotList.base.get() + store->slotList.blockSize * slot);
}

Item* ItemAt(Slot* slot, uint32_t item) {
  return reinterpret_cast<Item*>(slot->itemList.base.get() + slot->itemList.blockSize * item);
}

// The avatar list's entries, a Ptr each.
AvatarEntry* FirstOnSale(Inst* store) {
  return reinterpret_cast<AvatarEntry*>(store->onSale.base.get());
}

AvatarEntry* EndOnSale(Inst* store) {
  return reinterpret_cast<AvatarEntry*>(store->onSale.top.get());
}

// The list of avatars on sale emptied (its count cleared and top put back).
void ClearOnSale(Inst* store) {
  uint8_t* const first = store->onSale.base;
  store->onSale.listSize = 0;
  store->onSale.top = first;
}

// meItemListBinarySearch(block, key): the binary search's comparison of an item's tag with the key's: 1 when the key's
// is below (look lower), 2 when above, 0 when equal. (Stage 1 names the two the other way round.)
int32_t meItemListBinarySearch(void* block, void* key) {
  const int32_t blockTag = static_cast<Item*>(block)->tag;
  const int32_t keyTag = static_cast<Item*>(key)->tag;
  if (keyTag < blockTag) {
    return 1;
  }
  return keyTag > blockTag ? 2 : 0;
}
DETIP_NATIVE(sub_82409A08, meItemListBinarySearch);

// meSortItemsByTag(a, b): the sort's comparison of two items by tag: 1, -1 or 0.
int32_t meSortItemsByTag(const void* a, const void* b) {
  const int32_t first = static_cast<const Item*>(a)->tag;
  const int32_t second = static_cast<const Item*>(b)->tag;
  if (first > second) {
    return 1;
  }
  return first < second ? -1 : 0;
}
DETIP_NATIVE(sub_82409A30, meSortItemsByTag);

// A slot's items sorted by tag again when it holds any.
void SortSlotItems(Slot* slot) {
  ds::dsList2_s* const items = &slot->itemList;
  if (items->top.get() > items->base.get()) {
    crt::qsort(items->base, items->listSize, items->blockSize, meSortItemsByTag);
  }
}

// The item of a tag in a slot's items, null when it is not there or the slot holds no items.
Item* FindItem(Slot* slot, int32_t tag) {
  ds::dsList2_s* const items = &slot->itemList;
  Item key{};
  key.tag = tag;
  if (!(items->top.get() > items->base.get())) {
    return nullptr;
  }
  return static_cast<Item*>(ds::dsList2BinarySearch(items, items->base, items->top.get() - items->blockSize, meItemListBinarySearch, &key));
}

// Native only, after a store is read: the items of mods that are back put into their slots, and every slot's items sorted
// again, as the ids of the mods' tags may have moved since the save.
void PutBackWaiting(Inst* store) {
  for (uint32_t i = 0; i < store->numStoreSlots; ++i) {
    Slot* const slot = SlotAt(store, i);
    SortSlotItems(slot);
    const uint32_t room = store->numItems > slot->itemCount ? store->numItems - slot->itemCount : 0u;
    for (const StoreWaitingItem& waiting : GardenStoreWaiting().TakeReturned(slot->slotClass, room)) {
      StorePutBack(FindItem(slot, kStoreItemFree), waiting);
      ++slot->itemCount;
      SortSlotItems(slot);
    }
  }
  if (GardenStoreWaiting().Size() != 0) {
    platform::LogInfo("tags: {} packed things in the store wait for their mods", GardenStoreWaiting().Size());
  }
}

// The class's getSize.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_824091D8, meGetSize);

// meTagClass2SlotIndex(tagClass, inst): the store slot of a tag class (21 counts as 35): its index in the slot list,
// or one past the last when it has none. The original traps on a zero block size.
int32_t meTagClass2SlotIndex(int32_t tagClass, Inst* inst) {
  if (tagClass == 21) {
    tagClass = 35;
  }
  uint8_t* const first = inst->slotList.base;
  uint8_t* const end = inst->slotList.top;
  for (uint8_t* slot = first; slot < end; slot += sizeof(Slot)) {
    if (reinterpret_cast<Slot*>(slot)->slotClass == tagClass) {
      const int32_t offset = static_cast<int32_t>(slot - inst->slotList.base.get());
      return offset / static_cast<int32_t>(inst->slotList.blockSize);
    }
  }
  return static_cast<int32_t>(inst->numStoreSlots + 1);
}
DETIP_NATIVE(sub_824098D0, meTagClass2SlotIndex);

// meInstTick(inst): the clock steps on and the net sync ticks; the store full message's timer counts down with the
// scene's clock and never stays below 0 (a NaN becomes 0); a pending change is sent.
void meInstTick(Inst* inst) {
  SceneControlTick(&inst->base, SceneStepWhileRunning(inst->base.scene));
  scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &StoreFullTimer());
  if (!(StoreFullTimer() >= 0.0f)) {
    StoreFullTimer() = 0.0f;
  }
  if (inst->changed != 0) {
    entitySceneControlPinataStoreNetSyncSendUpdate(inst);
    inst->changed = 0;
  }
}
DETIP_NATIVE(sub_82409818, meInstTick);

// sub_82408DA8(msg, size) (name proposed: meReceiveStoreCursorMessage): a cursor's take back message from another
// machine (484): the avatars on sale are taken back (all of them when its flag is set, else the last one), and the
// cursor acknowledges it.
void meReceiveStoreCursorMessage(live::liveMsg_s* msg, uint32_t msgOffset) {
  cursor::cursorInst_s* cursor = nullptr;
  uint32_t all = 0;
  uint8_t* const buffer = live::UnpackLiveMsg(msg, msgOffset);
  const uint32_t bit = cursor::cursorNetSyncCompressCursorAndSceneFrom(buffer, 0, &cursor);
  net::netPackPinataCompressBoolFrom(buffer, &all, bit);
  if (cursor != nullptr) {
    if (all != 0) {
      entitySceneControlPinataStoreTakeBackAllOnSale();
    } else {
      entitySceneControlPinataStoreTakeBackLastOnSale();
    }
    cursor::cursorMarkerNetSyncSendAck(cursor);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82408DA8, meReceiveStoreCursorMessage);

// sub_82409938(tag, store, player) (name proposed: meCanUnpackTag): whether the garden's budget has room for the tag
// (its result). When it has not, Pinata Central's character (1831) says so (line 43) to the player, about the store
// for the ui's own player, else about the scene's other cursor.
uint32_t meCanUnpackTag(int32_t tag, Inst* store, uint32_t player) {
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  const int32_t available = garden::gardenBudgetGetIsTagAvailable(tag, support::supportPinataTagClassify(tag));
  if (available != 0) {
    return static_cast<uint32_t>(available);
  }
  void* about = nullptr;
  if (player == ui::uiSystemInstGetUserIndex()) {
    about = store;
  } else {
    app::appScene_s* const scene = store->base.scene;
    if (scene != nullptr) {
      about = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 1);
    }
  }
  game::gameEventSendCharacterFromTableEx(1831, 43, 0, nullptr, about, 0, 0, 0, nullptr, 0, 0, 1, 1, kNone, 0, player);
  return static_cast<uint32_t>(available);
}
DETIP_NATIVE(sub_82409938, meCanUnpackTag);

// meInstConstruct(inst, params, isSerialising): the store starts empty and closed (interaction state -2), its store
// full message held off for 5 seconds. Unless serialising, its layout comes from the globals asset
// ("aid_misc_pinata_store_aaaaglobals"): a record of type 1 gives the slot count and capacity (the slots made, every
// item free), each record of type 2 the class of the next slot. Always 1.
int32_t meInstConstruct(Inst* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, int32_t isSerialising) {
  constexpr uint32_t kRecordLayout = 1;
  constexpr uint32_t kRecordSlotClass = 2;
  constexpr float kMessageSeconds = 5.0f;  // 0x820E6E90
  char name[128];
  std::memcpy(name, "aid_misc_pinata_store_aaaaglobals", 34);
  std::memset(name + 34, 0, 94);
  StoreFullTimer() = kMessageSeconds;
  inst->subState = 0;
  inst->numStoreSlots = 0;
  inst->okToSell = 0;
  inst->storeAvatar = nullptr;
  inst->interactionState = kStateClosed;
  ds::dsList2ConstructX(&inst->onSale, static_cast<int32_t>(sizeof(AvatarEntry)), 30, 0);
  GardenStoreWaiting().Clear();  // native only: another garden's items wait with its own save
  if (isSerialising != 0) {
    return 1;
  }
  const auto* const data = static_cast<const entitySceneControlPinataStoreGlobals_s*>(asset::assetManOpen(name));
  uint32_t nextSlot = 0;
  for (const entitySceneControlPinataStoreGlobalsRecord_s& entry : data->records) {
    const entitySceneControlPinataStoreGlobalsRecord_s* const record = &entry;
    const uint32_t type = record->type;
    if (type == kRecordLayout) {
      const uint32_t slots = record->value0;
      inst->numStoreSlots = slots;
      inst->numItems = record->value1;
      ds::dsList2ConstructX(&inst->slotList, static_cast<int32_t>(sizeof(Slot)), static_cast<int32_t>(slots), 1);
      uint8_t* const end = inst->slotList.top;
      for (uint8_t* block = inst->slotList.base; block < end; block += sizeof(Slot)) {
        Slot* const slot = reinterpret_cast<Slot*>(block);
        ds::dsList2ConstructX(&slot->itemList, static_cast<int32_t>(sizeof(Item)), static_cast<int32_t>(inst->numItems), 1);
        uint8_t* const item = slot->itemList.base;
        uint8_t* const itemsEnd = slot->itemList.top;
        slot->changed = 0;
        for (uint8_t* free = item; free < itemsEnd; free += sizeof(Item)) {
          reinterpret_cast<Item*>(free)->tag = kStoreItemFree;
        }
      }
    } else if (type == kRecordSlotClass) {
      Slot* const slot = SlotAt(inst, nextSlot);
      ++nextSlot;
      slot->slotClass = static_cast<int32_t>(record->value0);
      slot->changed = 0;
    }
  }
  asset::assetManCloseData(data);
  return 1;
}
DETIP_NATIVE(sub_824092C8, meInstConstruct);

// The dsList2 release every list of the store inlines: its blocks freed unless they are none or the list keeps them
// spare, then the list cleared.
void ReleaseList(ds::dsList2_s* list) {
  uint8_t* const blocks = list->base;
  if (blocks != nullptr && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base);
  }
  list->base = nullptr;
  list->top = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
}

// meInstDestruct(inst): every slot's items' create data freed and its item list released, then the slot list and the
// list of avatars on sale. (The original also passes over a list whose blocks are -1, which host lists never are.)
void meInstDestruct(Inst* inst) {
  uint8_t* const end = inst->slotList.top;
  for (uint8_t* block = inst->slotList.base; block < end; block += sizeof(Slot)) {
    ds::dsList2_s* const items = &reinterpret_cast<Slot*>(block)->itemList;
    if (items->blockSize == 0) {
      continue;
    }
    uint8_t* const itemsEnd = items->top;
    for (uint8_t* item = items->base; item < itemsEnd; item += sizeof(Item)) {
      uint8_t* const data = reinterpret_cast<Item*>(item)->data;
      if (data != nullptr) {
        gl::glMemFree(data);
      }
    }
    ReleaseList(items);
  }
  ReleaseList(&inst->slotList);
  ReleaseList(&inst->onSale);
}
DETIP_NATIVE(sub_82409448, meInstDestruct);

// meInstMessage(inst, msg): 163 makes this the garden's store, 167 forgets it, 173 makes it the store and lets its
// object be interacted with; 128 for this store's interaction state (not cancelled) and 160 for its object close the
// store and take back what is on sale, and 160 also takes the avatar off sale. Then the scene controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  const auto garden = [inst] { return ControllerGarden(&inst->base); };
  switch (msg->id) {
    case 128: {
      const auto* const left = AsMsg<entitySceneControlPinataStoreMsgUserLeft_s>(msg);
      if (inst->interactionState == left->key && left->cancelled == 0) {
        entitySceneControlPinataStoreSetInteractionState(kStateClosed);
        entitySceneControlPinataStoreTakeBackAllOnSale();
      }
      break;
    }
    case 160: {
      avatar::avatarInst_s* const avatar = AsMsg<entitySceneControlPinataStoreMsgAvatarRemoved_s>(msg)->avatar;
      if (inst->storeAvatar.get() == avatar) {
        entitySceneControlPinataStoreSetInteractionState(kStateClosed);
        inst->storeAvatar = nullptr;
        entitySceneControlPinataStoreTakeBackAllOnSale();
      }
      ds::dsList2_s* const list = &inst->onSale;
      AvatarEntry* const end = EndOnSale(inst);
      uint32_t index = 0;
      for (AvatarEntry* entry = FirstOnSale(inst); entry < end; ++entry, ++index) {
        if (entry->get() == avatar) {
          *entry = nullptr;
          ds::dsList2RemoveBlock(list, list->base.get() + list->blockSize * index);
          break;
        }
      }
      break;
    }
    case 163: {
      garden::gardenMain_s* const data = garden();
      if (garden::gardenMainGetStore(data) != inst) {
        garden::gardenMainSetStore(data, inst);
      }
      break;
    }
    case 167:
      garden::gardenMainSetStore(garden(), nullptr);
      break;
    case 173: {
      garden::gardenMain_s* const data = garden();
      if (garden::gardenMainGetStore(data) != inst) {
        garden::gardenMainSetStore(data, inst);
      }
      avatar::avatarInst_s* const object = inst->storeAvatar;
      if (object != nullptr) {
        pinataobj::pinataobjSetInteractionPossible(object, 1);
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_824095B0, meInstMessage);

// The store's live messages: a client's cursor asks the host to sell (or take back) an avatar (482), to take back
// all (484) or what is on sale (486); the host answers (483).
constexpr uint32_t kMsgSellRequest = 482;
constexpr uint32_t kMsgSellReply = 483;
constexpr uint32_t kMsgTakeBackAll = 484;
constexpr uint32_t kMsgTakeBack = 486;
constexpr uint32_t kChannel = 6;

// The cursor's session member index packed at bit 0 of a send buffer; the bits it takes.
uint32_t PackCursorMember(uint8_t* buffer, const cursor::cursorInst_s* cursor) {
  const int32_t member = cursor::cursorInstGetSessionMember(cursor);
  live::netPackInst_s* const pack = net::netPackGetCursorMemberPack();
  net::netPackInstCompressTo(pack, buffer, &member, 0, 0);
  return net::netPackInstGetFirstEntryBits(pack);
}

}  // namespace

// sub_82408768(cursor, avatar, takeBack) (name proposed: meSendSellRequest): a client's cursor asks the host to sell
// the avatar (or take it back off sale), and waits for the reply.
void meSendSellRequest(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t takeBack) {
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  uint32_t bit = PackCursorMember(buffer, cursor);
  net::netPackCommonAvatarTo(buffer, &reinterpret_cast<obj::objInst_s*>(avatar)->_id.complete, bit, 1);
  bit += kGameIdBits;
  const uint32_t bits = PackFlag(buffer, takeBack != 0 ? 1u : 0u, bit);
  SendToHost(kMsgSellRequest, buffer, bits, kChannel);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(cursor), 1, 0);
}
DETIP_NATIVE(sub_82408768, meSendSellRequest);

// sub_82408C80(cursor) (name proposed: meSendTakeBackAll): a client's cursor asks the host to take back everything on
// sale.
void meSendTakeBackAll(cursor::cursorInst_s* cursor) {
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  const uint32_t bit = PackCursorMember(buffer, cursor);
  const uint32_t bits = PackFlag(buffer, 1, bit);
  SendToHost(kMsgTakeBackAll, buffer, bits, kChannel);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82408C80, meSendTakeBackAll);

// sub_82408E78(cursor, all) (name proposed: meSendTakeBack): a client's cursor asks the host to take back what is on
// sale (all of it when set), and empties its own list of avatars on sale.
void meSendTakeBack(cursor::cursorInst_s* cursor, uint32_t all) {
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  const uint32_t bit = PackCursorMember(buffer, cursor);
  const uint32_t bits = PackFlag(buffer, all != 0 ? 1u : 0u, bit);
  SendToHost(kMsgTakeBack, buffer, bits, kChannel);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  ClearOnSale(StoreOf(garden::gardenMainGetGarden()));
}
DETIP_NATIVE(sub_82408E78, meSendTakeBack);

namespace {

// sub_824085C0(msg, size) (name proposed: meReceiveStoreTarget): message 481 to a cursor of this machine (by its
// session key): with its flag set the cursor targets the avatar sent, its marker shows mode 19 and its token's ability
// 187 is on while avatars are on sale; else (or when the avatar is gone) the access denied sound plays. The cursor no
// longer waits for a reply either way.
void meReceiveStoreTarget(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint8_t key = 0;
  uint32_t done = 0;
  obj::gameIdComplete_s gameId{};
  uint8_t* const buffer = live::UnpackLiveMsg(msg, msgOffset);
  const uint32_t bit = net::netPackCommonCompressSessionKeyFrom(buffer, &key, 0);
  app::appScene_s* const scene = app::appSceneGetSceneById(1);
  cursor::cursorMain_s* const cursors = scene != nullptr ? scene::scenePinataGetCursors(app::appSceneGetPinata(scene)) : nullptr;
  cursor::cursorInst_s* const cursor = cursor::cursorMainGetCursor(cursors, key);
  if (cursor != nullptr) {
    const uint32_t flagBits = net::netPackPinataCompressBoolFrom(buffer, &done, bit);
    uint32_t took = done;
    if (took != 0) {
      net::netPackCommonAvatarFrom(buffer, &gameId, flagBits + bit, 1);
      avatar::avatarInst_s* const avatar = game::gameIdFindOwner(&gameId, 1, 1);
      if (avatar != nullptr) {
        cursor::meFillTargetInfoStructureEx(cursor::cursorInstGetTarget(cursor), avatar, 0, 0, 1);
      } else {
        took = 0;
      }
    }
    cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(cursor), 0, 0);
    if (took != 0) {
      cursor::cursorMarkerSetMarkerMode(cursor::cursorInstGetMarker(cursor), 19, 19);
      const int32_t onSale = entitySceneControlPinataStoreHasAvatarsOnSale();
      avatar::avatarInst_s* const token = cursor::cursorMarkerGetActiveToken(cursor::cursorInstGetMarker(cursor));
      support::supportPinataMsg_Send_AbilityModify(token, 187, static_cast<uint32_t>(onSale));
    } else {
      player::mePlayAccessDeniedSound();
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824085C0, meReceiveStoreTarget);

// sub_824088C8(msg, size) (name proposed: meReceiveSellRequest): on the host, a client's request to sell an avatar
// (when the store can take its tag) or take it back off sale (when it is on sale), answered to the cursor's member
// with whether it was done (483).
void meReceiveSellRequest(live::liveMsg_s* msg, uint32_t msgOffset) {
  cursor::cursorInst_s* cursor = nullptr;
  uint32_t sell = 0;
  obj::gameIdComplete_s gameId{};
  uint32_t done = 0;
  uint8_t* const received = live::UnpackLiveMsg(msg, msgOffset);
  const uint32_t bit = cursor::cursorNetSyncCompressCursorAndSceneFrom(received, 0, &cursor);
  net::netPackCommonAvatarFrom(received, &gameId, bit, 1);
  avatar::avatarInst_s* const avatar = game::gameIdFindOwner(&gameId, 1, 1);
  net::netPackPinataCompressBoolFrom(received, &sell, bit + kGameIdBits);
  live::meLiveMsgsInstReleaseDataBuffer(received);
  if (cursor == nullptr) {
    return;
  }
  if (avatar != nullptr) {
    if (sell != 0) {
      if (entitySceneControlPinataStoreCanPackTag(avatar->_pinata.tag, 0) != 0) {
        entitySceneControlPinataStoreTryToSellAvatar(avatar);
        done = 1;
      }
    } else if (entitySceneControlPinataStoreIsOnSale(avatar) != 0) {
      entitySceneControlPinataStoreTakeOffSale(avatar);
      done = 1;
    }
  }
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  const uint32_t cursorBits = cursor::cursorNetSyncCompressCursorAndSceneTo(buffer, cursor, 0);
  const uint32_t doneEnd = net::netPackPinataCompressBoolTo(buffer, done, cursorBits) + cursorBits;
  const uint32_t sellEnd = net::netPackPinataCompressBoolTo(buffer, sell, doneEnd) + doneEnd;
  net::netPackCommonAvatarTo(buffer, &reinterpret_cast<obj::objInst_s*>(avatar)->_id.complete, sellEnd, 1);
  const uint32_t bits = sellEnd + kGameIdBits;
  const int32_t member = cursor::cursorInstGetSessionMember(cursor);
  live::liveSessionInst_s* const session = live::liveSessionsGetInstance(live::kSessionKeyCurrent);
  if (session != nullptr && IsSessionRunning(session) && IsMemberConnected(session, member)) {
    void* const address = live::liveSessionGroupGetAddress(live::liveSessionInstGetMembers(session), static_cast<uint8_t>(member));
    if (address != nullptr) {
      live::liveMsgsOutboxSendEx(0, live::kSessionKeyCurrent, 1, kMsgSellReply, kChannel, nullptr, buffer, bits, address, 0, 1, 0, 0);
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824088C8, meReceiveSellRequest);

// sub_82408B40(msg, size) (name proposed: meReceiveSellReply): the host's answer to this machine's sell request: the
// cursor no longer waits; when it was done the avatar is put on sale (or taken back off sale), else the access denied
// sound plays.
void meReceiveSellReply(live::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t done = 0;
  cursor::cursorInst_s* cursor = nullptr;
  uint32_t sell = 0;
  obj::gameIdComplete_s gameId{};
  uint8_t* const buffer = live::UnpackLiveMsg(msg, msgOffset);
  const uint32_t bit = cursor::cursorNetSyncCompressCursorAndSceneFrom(buffer, 0, &cursor);
  const uint32_t doneEnd = net::netPackPinataCompressBoolFrom(buffer, &done, bit) + bit;
  const uint32_t sellEnd = net::netPackPinataCompressBoolFrom(buffer, &sell, doneEnd) + doneEnd;
  net::netPackCommonAvatarFrom(buffer, &gameId, sellEnd, 1);
  avatar::avatarInst_s* const avatar = game::gameIdFindOwner(&gameId, 1, 1);
  if (cursor != nullptr) {
    cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(cursor), 0, 0);
    if (done != 0 && avatar != nullptr) {
      if (sell != 0) {
        entitySceneControlPinataStorePutOnSale(avatar);
      } else {
        entitySceneControlPinataStoreTakeOffSale(avatar);
      }
    } else {
      player::mePlayAccessDeniedSound();
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82408B40, meReceiveSellReply);

// sub_82408FC0(msg, size) (name proposed: meReceiveTakeBack): on the host, a client cursor's request to take back
// what is on sale: everything is packed back (and the store's list repopulated when its ui is up) when the flag is
// set, else taken back off sale; the store closes and the cursor acknowledges it.
void meReceiveTakeBack(live::liveMsg_s* msg, uint32_t msgOffset) {
  cursor::cursorInst_s* cursor = nullptr;
  uint32_t all = 0;
  uint8_t* const buffer = live::UnpackLiveMsg(msg, msgOffset);
  const uint32_t bit = cursor::cursorNetSyncCompressCursorAndSceneFrom(buffer, 0, &cursor);
  net::netPackPinataCompressBoolFrom(buffer, &all, bit);
  if (cursor != nullptr) {
    if (all != 0) {
      entitySceneControlPinataStorePackAvatarsOnSale();
      if (ui::uiStore_s* const store = ui::StoreOpen(); store != nullptr) {
        ui::Store__PopulateList(store);
      }
    } else {
      entitySceneControlPinataStoreTakeBackAllOnSale();
    }
    entitySceneControlPinataStoreSetInteractionState(kStateClosed);
    cursor::cursorMarkerNetSyncSendAck(cursor);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82408FC0, meReceiveTakeBack);

// The egg setting a part's colour item (720, 721 or 722 before its transmute) gives, 0 for any other.
uint32_t EggSetting(const Item* item, uint32_t for720, uint32_t for721, uint32_t for722) {
  switch (item->tagBeforeTransmute) {
    case 720:
      return for720;
    case 721:
      return for721;
    case 722:
      return for722;
    default:
      return 0;
  }
}

// sub_8240A960(store, tag, slot) (name proposed: meCombineEggParts): once a slot holds the egg (719) and its three
// parts (723 to 725), packing one of them makes the egg: the parts' colours set the store's egg data and its roll a
// random 1 to 3, the four items are freed and an egg item (208) takes the first one's place, the slot sorted again.
void meCombineEggParts(Inst* store, int32_t tag, Slot* slot) {
  constexpr int32_t kTagEggItem = 719;
  constexpr int32_t kTagEgg = 208;
  constexpr float kEggRollRange = 3.0f;  // 0x8212B3DC
  if (tag != 719 && !(tag > 722 && tag <= 725)) {
    return;
  }
  Item* const egg = FindItem(slot, kTagEggItem);
  if (egg == nullptr) {
    return;
  }
  Item* const partA = FindItem(slot, 723);
  if (partA == nullptr) {
    return;
  }
  Item* const partB = FindItem(slot, 724);
  if (partB == nullptr) {
    return;
  }
  Item* const partC = FindItem(slot, 725);
  if (partC == nullptr) {
    return;
  }
  if (const uint32_t setting = EggSetting(partC, 3, 2, 1); setting != 0) {
    store->eggData.colourC = setting;
  }
  if (const uint32_t setting = EggSetting(partA, 1, 2, 3); setting != 0) {
    store->eggData.colourA = static_cast<uint8_t>(setting);
  }
  if (const uint32_t setting = EggSetting(partB, 1, 2, 3); setting != 0) {
    store->eggData.colourB = static_cast<uint8_t>(setting);
  }
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  store->eggData.roll = static_cast<uint8_t>(ml::fpu::ConvertToInt32TowardZero(unit * kEggRollRange + 1.0f));
  entitySceneControlPinataStoreFreeSlot(slot, egg);
  entitySceneControlPinataStoreFreeSlot(slot, partA);
  entitySceneControlPinataStoreFreeSlot(slot, partB);
  entitySceneControlPinataStoreFreeSlot(slot, partC);
  egg->specialFlags = 0;
  egg->tag = kTagEgg;
  egg->sizeInBytes = 0;
  egg->data = nullptr;
  ++slot->itemCount;
  SortSlotItems(slot);
}
DETIP_NATIVE(sub_8240A960, meCombineEggParts);

// The egg data sub structure through the egg avatar's dino serialiser (the same record).
int32_t EggDataSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreEggData_s* egg) {
  return entity::entityAvatarPinataEggDino_Serialise(stream, reinterpret_cast<entity::entityAvatarPinataEggDino_s*>(egg));
}

}  // namespace

// entitySceneControlPinataStoreClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own: its size, constructor, destructor, an empty draw, messages and tick, and the net
// sync create set.
obj::objFunc_s* entitySceneControlPinataStoreClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    obj::objFunc_s& objFuncs = funcs.__objFunc;
    objFuncs.getSize = meGetSize;
    objFuncs.constructor = ConstructSlot<meInstConstruct>;
    objFuncs.destructor = DestructSlot<meInstDestruct>;
    funcs.draw = NullDraw;
    objFuncs.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    obj::objNetSyncFunctionSet_s& create = objFuncs.netsync[obj::kSetCreate];
    create.netSyncPackGeneric = entitySceneControlPinataStoreNetSyncPackCreate;
    create.netSyncUnpackGeneric = entitySceneControlPinataStoreNetSyncUnpackCreate;
    create.netSyncGetGenericSize = entitySceneControlPinataStoreNetSyncGetCreateSize;
    create.netSyncGetGenericParamsSize = entitySceneControlPinataStoreNetSyncGetCreateParamsSize;
    create.netSyncGenericExecute = entitySceneControlPinataStoreNetSyncCreateExecute;
  });
}
DETIP_NATIVE(sub_824091F0, entitySceneControlPinataStoreClassFuncGet);

// entitySceneControlPinataStoreTryToSellAvatar(avatar): an avatar not on sale yet whose tag the store can pack is put
// on sale (1); else 0.
int32_t entitySceneControlPinataStoreTryToSellAvatar(avatar::avatarInst_s* avatar) {
  const int32_t tag = avatar->_pinata.tag;
  if (entitySceneControlPinataStoreIsOnSale(avatar) != 0) {
    return 0;
  }
  if (entitySceneControlPinataStoreCanPackTag(tag, 0) == 0) {
    return 0;
  }
  entitySceneControlPinataStorePutOnSale(avatar);
  return 1;
}
DETIP_NATIVE(sub_8240A1B8, entitySceneControlPinataStoreTryToSellAvatar);

// entitySceneControlPinataStoreHasAvatarsOnSale(): whether the store's list of avatars on sale is not empty.
int32_t entitySceneControlPinataStoreHasAvatarsOnSale() {
  Inst* const store = StoreOf(ActiveSceneGarden());
  return store->onSale.base.get() != store->onSale.top.get() ? 1 : 0;
}
DETIP_NATIVE(sub_8240A5A8, entitySceneControlPinataStoreHasAvatarsOnSale);

// entitySceneControlPinataStoreIsOnSale(avatar): whether the avatar is in the store's list of avatars on sale.
int32_t entitySceneControlPinataStoreIsOnSale(const avatar::avatarInst_s* avatar) {
  Inst* const store = StoreOf(ActiveSceneGarden());
  AvatarEntry* const end = EndOnSale(store);
  for (AvatarEntry* entry = FirstOnSale(store); entry < end; ++entry) {
    if (entry->get() == avatar) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8240A7B0, entitySceneControlPinataStoreIsOnSale);

// entitySceneControlPinataStoreSetInteractionState(state): the store's interaction state byte; its object may be
// interacted with only in state -2.
void entitySceneControlPinataStoreSetInteractionState(int32_t state) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  Inst* const store = StoreOf(garden);
  if (store == nullptr) {
    return;
  }
  store->interactionState = static_cast<int8_t>(state);
  const uint32_t possible = static_cast<int8_t>(state) == kStateClosed ? 1u : 0u;
  pinataobj::pinataobjSetInteractionPossible(StoreOf(garden)->storeAvatar, possible);
}
DETIP_NATIVE(sub_8240A8B8, entitySceneControlPinataStoreSetInteractionState);

// entitySceneControlPinataStoreGetInteractionState(): the store's interaction state byte (zero extended), or -2
// without a store.
uint32_t entitySceneControlPinataStoreGetInteractionState() {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return 0xFFFFFFFEu;
  }
  const Inst* const store = StoreOf(garden);
  if (store == nullptr) {
    return 0xFFFFFFFEu;
  }
  return static_cast<uint8_t>(store->interactionState);
}
DETIP_NATIVE(sub_8240A910, entitySceneControlPinataStoreGetInteractionState);

// entitySceneControlPinataStoreFreeSlot(slot, item): an item's create data freed and the item emptied (tag 1), one
// item fewer in the slot. (Stage 1 names the two store and slot.)
void entitySceneControlPinataStoreFreeSlot(entitySceneControlPinataStoreSlot_s* slot, entitySceneControlPinataStoreItem_s* item) {
  if (item == nullptr) {
    return;
  }
  uint8_t* const buffer = item->data;
  if (buffer != nullptr) {
    gl::glMemFree(buffer);
  }
  item->data = nullptr;
  item->sizeInBytes = 0;
  item->specialFlags = 0;
  item->tag = kStoreItemFree;
  --slot->itemCount;
}
DETIP_NATIVE(sub_8240AC18, entitySceneControlPinataStoreFreeSlot);

// entitySceneControlPinataStoreInstPtr_Serialise(stream, pointer): the pointer to the store controller (4 bytes on the
// guest): storeControllerInst.
int32_t entitySceneControlPinataStoreInstPtr_Serialise(serialise::serialiseStream_s* stream, Ptr<entitySceneControlPinataStoreInst_s>* pointer) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Ptr<entitySceneControlPinataStoreInst_s>));
  serialise::RWPointer(stream, pointer, "storeControllerInst");
  return 1;
}
DETIP_NATIVE(sub_8240AC90, entitySceneControlPinataStoreInstPtr_Serialise);

// entitySceneControlPinataStoreGetStoreFull(): whether every slot of the active garden's store holds as many items as
// a slot can.
int32_t entitySceneControlPinataStoreGetStoreFull() {
  Inst* const store = StoreOf(ActiveSceneGarden());
  const uint32_t slots = store->numStoreSlots;
  const uint32_t capacity = store->numItems;
  for (uint32_t i = 0; i < slots; ++i) {
    if (capacity != SlotAt(store, i)->itemCount) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82409C18, entitySceneControlPinataStoreGetStoreFull);

// sub_8240A828() (name proposed: entitySceneControlPinataStorePackAvatarsOnSale): every avatar on sale packed into the
// store, and the list of avatars on sale emptied. Always 1.
int32_t entitySceneControlPinataStorePackAvatarsOnSale() {
  Inst* const store = StoreOf(ActiveSceneGarden());
  AvatarEntry* const end = EndOnSale(store);
  for (AvatarEntry* entry = FirstOnSale(store); entry < end; ++entry) {
    entitySceneControlPinataStorePackAvatar(*entry, 0);
  }
  ClearOnSale(store);
  return 1;
}
DETIP_NATIVE(sub_8240A828, entitySceneControlPinataStorePackAvatarsOnSale);

// sub_8240A4A0() (name proposed: entitySceneControlPinataStoreTakeBackLastOnSale): the last avatar on sale taken off
// sale: on the host it is unmarked and its store and juice marks cleared, then it leaves the list. Returns it, null
// when there is none. The original traps on a zero block size.
avatar::avatarInst_s* entitySceneControlPinataStoreTakeBackLastOnSale() {
  Inst* const store = StoreOf(ActiveSceneGarden());
  ds::dsList2_s* const list = &store->onSale;
  uint8_t* const end = list->top;
  if (end == list->base.get()) {
    return nullptr;
  }
  AvatarEntry* const last = reinterpret_cast<AvatarEntry*>(end - list->blockSize);
  if (last == nullptr || last->get() == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* const avatar = *last;
  if (live::liveSessionInstIsClient(0) == 0) {
    support::supportPinataMsg_Send_AvatarUnmarked(avatar);
    support::supportPinataMsg_Send_StoreMark(*last, 0);
    pinatajuice::pinatajuiceNetSyncSendMarked(*last, 0);
  }
  uint8_t* const first = list->base;
  const int32_t blockSize = list->blockSize;
  avatar::avatarInst_s* const taken = *last;
  const int32_t index = static_cast<int32_t>(reinterpret_cast<uint8_t*>(last) - first) / blockSize;
  ds::dsList2RemoveBlock(list, first + index * blockSize);
  return taken;
}
DETIP_NATIVE(sub_8240A4A0, entitySceneControlPinataStoreTakeBackLastOnSale);

// sub_8240A608() (name proposed: entitySceneControlPinataStoreTakeBackAllOnSale): every avatar on sale taken off sale
// and the list emptied. On the host each one is unmarked, its store mark cleared and its game id packed, and the
// batch is sent to the other machines. 0 without a store, else 1.
int32_t entitySceneControlPinataStoreTakeBackAllOnSale() {
  garden::gardenMain_s* const garden = ActiveSceneGarden();
  Inst* const store = garden != nullptr ? StoreOf(garden) : nullptr;
  if (store == nullptr) {
    return 0;
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    ClearOnSale(store);
    return 1;
  }
  live::netPackInst_s* const countPack = net::netPackPinataGetCountPack();
  auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  AvatarEntry* const end = EndOnSale(store);
  uint32_t bit = net::netPackInstGetBits(countPack);
  uint32_t taken = 0;
  for (AvatarEntry* entry = FirstOnSale(store); entry < end; ++entry) {
    avatar::avatarInst_s* const avatar = *entry;
    if (avatar == nullptr) {
      continue;
    }
    support::supportPinataMsg_Send_AvatarUnmarked(avatar);
    support::supportPinataMsg_Send_StoreMark(*entry, 0);
    net::netPackCommonAvatarTo(buffer, &reinterpret_cast<obj::objInst_s*>(entry->get())->_id.complete, bit, 1);
    bit += kGameIdBits;
    ++taken;
  }
  ClearOnSale(store);
  if (taken != 0) {
    net::netPackInstCompressTo(countPack, buffer, &taken, 0, 0);
    pinatajuice::pinatajuiceNetSyncSendBatchGardenB(buffer, bit);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return 1;
}
DETIP_NATIVE(sub_8240A608, entitySceneControlPinataStoreTakeBackAllOnSale);

// sub_8240A0E0(store, slot, item) (name proposed: entitySceneControlPinataStoreSellItem): an item of a slot sold: its
// value credited to the host player (a negative one debited), the item freed and the slot sorted again, both marked
// changed. 0 for no such item.
int32_t entitySceneControlPinataStoreSellItem(entitySceneControlPinataStoreInst_s* store, uint32_t slot, uint32_t item) {
  if (slot >= store->numStoreSlots || item >= store->numItems) {
    return 0;
  }
  Slot* const slotAddr = SlotAt(store, slot);
  Item* const itemAddr = ItemAt(slotAddr, item);
  if (itemAddr == nullptr || itemAddr->tag == kStoreItemFree) {
    return 0;
  }
  player::playerInst_s* const host = player::playerMainGetHost();
  const int32_t value = itemAddr->saleValue;
  if (value >= 0) {
    player::playerCreditsCredit(host, static_cast<uint32_t>(value));
  } else {
    player::playerCreditsDebit(host, static_cast<uint32_t>(-value));
  }
  entitySceneControlPinataStoreFreeSlot(slotAddr, itemAddr);
  SortSlotItems(slotAddr);
  store->changed = 1;
  slotAddr->changed = 1;
  return 1;
}
DETIP_NATIVE(sub_8240A0E0, entitySceneControlPinataStoreSellItem);

// sub_8240A228(avatar) (name proposed: entitySceneControlPinataStorePutOnSale): the avatar added to the list of avatars
// on sale; on the host it is marked packed and for the store, its juice's float icon raised to 38 at least, and the
// mark sent. 0 when the list could not grow.
int32_t entitySceneControlPinataStorePutOnSale(avatar::avatarInst_s* avatar) {
  constexpr int32_t kIconOnSale = 38;
  Inst* const store = StoreOf(ActiveSceneGarden());
  auto* const block = static_cast<AvatarEntry*>(ds::dsList2Insert(&store->onSale));
  if (block == nullptr) {
    return 0;
  }
  *block = avatar;
  if (live::liveSessionInstIsClient(0) == 0) {
    support::supportPinataMsg_Send_AvatarPacked(avatar);
    support::supportPinataMsg_Send_StoreMark(avatar, 1);
    auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
    juice->floaticons.highestPriority = std::max(juice->floaticons.highestPriority, kIconOnSale);
    pinatajuice::pinatajuiceNetSyncSendMarked(avatar, 1);
  }
  return 1;
}
DETIP_NATIVE(sub_8240A228, entitySceneControlPinataStorePutOnSale);

// entitySceneControlPinataStoreCanPackTag(tag, showMessage): whether the store has room for one more pinata of the
// tag's class: its slot with the ones on sale of the class below a slot's capacity, and a free item (tag 1) in it. A
// full slot shows the store full message (character 383, line 253) once its 5 second timer has run out, when asked.
int32_t entitySceneControlPinataStoreCanPackTag(int32_t tag, uint32_t showMessage) {
  constexpr float kMessageSeconds = 5.0f;  // 0x820E6E90
  Inst* const store = StoreOf(ActiveSceneGarden());
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (store == nullptr) {
    return 0;
  }
  const uint32_t slot = static_cast<uint32_t>(meTagClass2SlotIndex(tagClass, store));
  if (slot >= store->numStoreSlots) {
    return 0;
  }
  Slot* const slotAddr = SlotAt(store, slot);
  uint32_t onSale = 0;
  AvatarEntry* const end = EndOnSale(store);
  for (AvatarEntry* entry = FirstOnSale(store); entry < end; ++entry) {
    if (static_cast<int32_t>(entry->get()->_pinata.tagClass) == tagClass) {
      ++onSale;
    }
  }
  if (slotAddr->itemCount + onSale >= store->numItems) {
    if (showMessage == 0) {
      return 0;
    }
    Inst* const messageStore = StoreOf(ActiveSceneGarden());
    if (StoreFullTimer() > 0.0f) {
      return 0;
    }
    StoreFullTimer() = kMessageSeconds;
    // The original leaves the store in r6, which the call reads as its first value.
    game::gameEventSendCharacterFromTableArgListAButton(383, 253, 0, messageStore, 0, nullptr, nullptr, 0);
    return 0;
  }
  return FindItem(slotAddr, kStoreItemFree) != nullptr ? 1 : 0;
}
DETIP_NATIVE(sub_82409A58, entitySceneControlPinataStoreCanPackTag);

// entitySceneControlPinataStoreUnpackAvatar(store, slot, item, player): an item of a slot taken out of the store when
// the garden's budget allows it: an egg (tag 208) is made at the player's cursor's drop point (the shown cursor for the
// ui's own player, else the other) at half size with the store's egg data; any other pinata is made again from its
// packed create data. The new avatar belongs to the garden (owner 8), its juice's persistent alpha is 1, and the
// cursor's marker carries it. The item is freed, the slot sorted again and both marked changed. Returns the avatar,
// null for none. Natively an item whose message makes nothing is freed too (the original goes on with address 0).
avatar::avatarInst_s* entitySceneControlPinataStoreUnpackAvatar(entitySceneControlPinataStoreInst_s* store, uint32_t slot, uint32_t item, uint32_t player) {
  constexpr int32_t kTagEgg = 208;
  constexpr int32_t kOwnerGarden = 8;
  constexpr float kEggScale = 0.5f;  // 0x820CC70C
  if (slot >= store->numStoreSlots || item >= store->numItems) {
    return nullptr;
  }
  Slot* const slotAddr = SlotAt(store, slot);
  Item* const itemAddr = ItemAt(slotAddr, item);
  if (itemAddr == nullptr || itemAddr->tag == kStoreItemFree) {
    return nullptr;
  }
  if (meCanUnpackTag(itemAddr->tag, store, player) == 0) {
    return nullptr;
  }
  uint32_t size = 0;
  app::appScene_s* const scene = store->base.scene;
  // Retail quirk: without a scene the cursor is read through address 0; natively there is none.
  cursor::cursorInst_s* cursor = nullptr;
  if (scene != nullptr) {
    cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), player == ui::uiSystemInstGetUserIndex() ? 0u : 1u);
  }
  avatar::avatarInst_s* avatar = nullptr;
  if (itemAddr->tag == kTagEgg) {
    const ml::mlRot_s rotation{0.0f, 0.0f, 0.0f};
    avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, cursor::cursorInstGetDropPosition(cursor), &rotation, kTagEgg, 0u, 0, kEggScale, 1.0f);
    entity::entityAvatarPinataEggSetMode(avatar, 1, 0);
    auto* const dino = reinterpret_cast<entitySceneControlPinataStoreEggData_s*>(entity::entityAvatarPinataEggGetDino(avatar));
    const uint8_t roll = store->eggData.roll;
    const uint8_t colourA = store->eggData.colourA;
    const uint32_t colourC = store->eggData.colourC;
    dino->colourB = store->eggData.colourB;
    dino->roll = roll;
    dino->colourA = colourA;
    dino->colourC = colourC;
  } else {
    obj::objNetSyncCreateParams_s* const params = obj::objNetSyncUnpackDOV2CreateParams(itemAddr->data, &size, nullptr);
    avatar = reinterpret_cast<avatar::avatarInst_s*>(obj::objNetSyncExecuteDOV2CreateParams(params));
    gl::glMemFree(params);
  }
  if (avatar == nullptr) {
    platform::LogWarn("store: the packed item of tag {} could not be made again and is taken out of the store", itemAddr->tag);
    entitySceneControlPinataStoreFreeSlot(slotAddr, itemAddr);
    SortSlotItems(slotAddr);
    store->changed = 1;
    slotAddr->changed = 1;
    return nullptr;
  }
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  support::supportPinataMsg_Send_SetOwner(avatar, kOwnerGarden);
  juice->colour.persistentAlphaScalar = 1.0f;
  juice->owner = kOwnerGarden;
  cursor::cursorMarkerCarry(cursor::cursorInstGetMarker(cursor), avatar, 1, 0, 3);
  entitySceneControlPinataStoreFreeSlot(slotAddr, itemAddr);
  SortSlotItems(slotAddr);
  store->changed = 1;
  slotAddr->changed = 1;
  return avatar;
}
DETIP_NATIVE(sub_82409CA8, entitySceneControlPinataStoreUnpackAvatar);

// entitySceneControlPinataStorePackAvatar(avatar, notify): the avatar packed into a free item of its class's slot: its
// tag, the size and buffer of its create data, its juice's tag before a transmute and its value; it leaves the scene.
// When notified it gets message 370 and is marked packed first. The slot is sorted again, the egg parts combined and
// both marked changed. 1 when the item holds the data.
int32_t entitySceneControlPinataStorePackAvatar(avatar::avatarInst_s* avatar, uint32_t notify) {
  constexpr uint32_t kMsgPacked = 370;
  Inst* const store = StoreOf(ActiveSceneGarden());
  if (avatar == nullptr) {
    return 0;
  }
  uint32_t written = 0;
  uint32_t bits = 0;
  obj::objInst_s* const object = reinterpret_cast<obj::objInst_s*>(avatar);
  const int32_t tag = avatar->_pinata.tag;
  obj::objNetSyncGetUpdateSize(5, object, object->defId, &bits);
  const uint32_t bytes = (net::netPackCommonGetWorkspace()->doWithSizeAndObjDefIdAndParamsAidMaster.sizeInBits + bits + 7) >> 3;
  int32_t tagClass = support::supportPinataTagClassify(tag);
  if (tagClass == 21) {
    tagClass = 35;
  }
  uint8_t* const end = store->slotList.top;
  uint8_t* block = store->slotList.base;
  while (block < end && tagClass != reinterpret_cast<Slot*>(block)->slotClass) {
    block += sizeof(Slot);
  }
  if (block >= end) {
    return 0;
  }
  Slot* const slotAddr = reinterpret_cast<Slot*>(block);
  Item* const itemAddr = FindItem(slotAddr, kStoreItemFree);
  if (itemAddr == nullptr) {
    return 0;
  }
  if (notify != 0) {
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, kMsgPacked);
    SendMsg(object, &msg);
    support::supportPinataMsg_Send_AvatarPacked(avatar);
  }
  auto* const buffer = static_cast<uint8_t*>(gl::glMemAlloc(bytes));
  obj::objNetSyncPackDOV2Create(object, buffer, &written);
  itemAddr->tag = tag;
  itemAddr->sizeInBytes = bytes;
  itemAddr->specialFlags = 0;
  itemAddr->data = buffer;
  itemAddr->tagBeforeTransmute = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get())->tagBeforeTransmute;
  itemAddr->saleValue = support::supportPinataMsg_Send_CalculateValue(avatar, 1, 1);
  scene::sceneAvatarRemoveInstX(avatar);
  const int32_t packed = itemAddr->data != nullptr ? 1 : 0;
  if (packed != 0) {
    ++slotAddr->itemCount;
  }
  SortSlotItems(slotAddr);
  meCombineEggParts(store, tag, slotAddr);
  store->changed = 1;
  slotAddr->changed = 1;
  return packed;
}
DETIP_NATIVE(sub_82409EB8, entitySceneControlPinataStorePackAvatar);

// entitySceneControlPinataStoreItem_Serialise(stream, item): the item (24 bytes on the guest): tag, specialFlags,
// sizeInBytes, the create data's &blockSize (0 without data; read into a local, the data allocated cleared on a read)
// and the data itself as a block (digitalObj) when it has a size, saleValue, tagBeforeTransmute. Native only: the mod tags
// in the data with their keys (tags_raw.h), by which a read puts the ids they have now into it, or sets an item whose own
// mod is missing aside (GardenStoreWaiting).
int32_t entitySceneControlPinataStoreItem_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreItem_s* item) {
  using namespace serialise;
  uint32_t blockSize = 0;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Item));
  RWTagLeaveSuccess(stream, &item->tag, "tag");
  RWInt(stream, &item->specialFlags, "specialFlags");
  RWInt(stream, &item->sizeInBytes, "sizeInBytes");
  const uint32_t type = stream->streamType;
  const bool reading = type == kStreamRead;
  if (!reading) {
    blockSize = item->data != nullptr ? item->sizeInBytes : 0u;
  }
  if (type == kStreamRead) {
    stream->success = serialiseStreamReadIntX(stream, &blockSize, "&blockSize");
  } else if (type == kStreamWrite) {
    stream->success = serialiseStreamWriteIntX(stream, blockSize, "&blockSize");
  }
  if (item->sizeInBytes != 0) {
    if (reading) {
      item->data = static_cast<uint8_t*>(gl::glMemAllocCleared(blockSize));
    }
    serialiseStreamRW_BlockX(stream, item->data, "digitalObj", blockSize);
  }
  RWInt(stream, &item->saleValue, "saleValue");
  RWTagLeaveSuccess(stream, &item->tagBeforeTransmute, "tagBeforeTransmute");
  tags::RawTags rawTags;
  if (type == kStreamWrite) {
    rawTags = tags::PackedTags(item->data, 0u);
  }
  tags::RWRawTags(stream, &rawTags);
  if (!reading || rawTags.empty()) {
    return 1;
  }
  if (std::string missing = tags::MissingOwnKey(rawTags); !missing.empty()) {
    GardenStoreWaiting().SetAside(item, std::move(missing), rawTags);
  } else {
    tags::RestorePacked(item->data, item->sizeInBytes, rawTags);
  }
  return 1;
}
DETIP_NATIVE(sub_8240ACE8, entitySceneControlPinataStoreItem_Serialise);

// entitySceneControlPinataStoreSlot_Serialise(stream, slot): the slot (32 bytes on the guest): slotClass, itemCount,
// itemList.
int32_t entitySceneControlPinataStoreSlot_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreSlot_s* slot) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Slot));
  RWIntLeaveSuccess(stream, &slot->slotClass, "slotClass");
  RWInt(stream, &slot->itemCount, "itemCount");
  ds::dsList2_s* const items = &slot->itemList;
  for (uint8_t* item = ds::dsList2SerialiseInitX(stream, items, static_cast<int32_t>(sizeof(Item)), "itemList"); item != nullptr; item = ds::dsList2SerialiseLoopX(stream, items, item)) {
    entitySceneControlPinataStoreItem_Serialise(stream, reinterpret_cast<Item*>(item));
  }
  slot->itemCount -= GardenStoreWaiting().StampClass(slot->slotClass);  // native only: the items just set aside
  return 1;
}
DETIP_NATIVE(sub_8240AF58, entitySceneControlPinataStoreSlot_Serialise);

// entitySceneControlPinataStoreInst_Serialise(stream, inst): the inst (240 bytes on the guest): numStoreSlots,
// numItems, okToSell, slotList, subState, eggData, storeAvatar.
int32_t entitySceneControlPinataStoreInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeEggDino = static_cast<uint32_t>(-19523);  // 4294947773
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  RWInt(stream, &inst->numStoreSlots, "numStoreSlots");
  RWInt(stream, &inst->numItems, "numItems");
  RWBool(stream, &inst->okToSell, "okToSell");
  ds::dsList2_s* const slots = &inst->slotList;
  for (uint8_t* slot = ds::dsList2SerialiseInitX(stream, slots, static_cast<int32_t>(sizeof(Slot)), "slotList"); slot != nullptr; slot = ds::dsList2SerialiseLoopX(stream, slots, slot)) {
    entitySceneControlPinataStoreSlot_Serialise(stream, reinterpret_cast<Slot*>(slot));
  }
  RWIntLeaveSuccess(stream, &inst->subState, "subState");
  RWStructure(stream, &inst->eggData, "eggData", kNodeEggDino, 1, EggDataSerialise);
  RWPointer(stream, &inst->storeAvatar, "storeAvatar");
  GardenStoreWaiting().Serialise(stream);  // native only
  if (stream->streamType == kStreamRead && (tags::AnyModTags() || GardenStoreWaiting().Size() != 0)) {
    PutBackWaiting(inst);
  }
  return 1;
}
DETIP_NATIVE(sub_8240B078, entitySceneControlPinataStoreInst_Serialise);

// sub_824090A8([unused], msg, size) (name proposed: entitySceneControlPinataStoreNetSyncHandleMessage): a store live
// message handed to its handler by its type (477 to 486, in the type's low half word). Always 0.
int32_t entitySceneControlPinataStoreNetSyncHandleMessage([[maybe_unused]] void* unused, live::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t type = 0;
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, &type, 0, msgOffset);
  switch (type & 0xFFFFu) {
    case 477:
      entitySceneControlPinataStore_meHandleCursorPurchase(msg, msgOffset);
      break;
    case 478:
      entitySceneControlPinataStore_meHandlePurchaseReply(msg, msgOffset);
      break;
    case 479:
      entitySceneControlPinataStoreNetSyncHandleUpdate(msg, msgOffset);
      break;
    case 480:
      entitySceneControlPinataStore_meHandleMarkerPurchase(msg, msgOffset);
      break;
    case 481:
      meReceiveStoreTarget(msg, msgOffset);
      break;
    case kMsgSellRequest:
      meReceiveSellRequest(msg, msgOffset);
      break;
    case kMsgSellReply:
      meReceiveSellReply(msg, msgOffset);
      break;
    case kMsgTakeBackAll:
      meReceiveStoreCursorMessage(msg, msgOffset);
      break;
    case kMsgTakeBack:
      meReceiveTakeBack(msg, msgOffset);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_824090A8, entitySceneControlPinataStoreNetSyncHandleMessage);

// sub_8240A310(avatar) (name proposed: entitySceneControlPinataStoreTakeOffSale): an avatar on sale taken off sale:
// unless a live session is in play, it is told (message 320 with its scene) and so is the avatar of its entry (371),
// and its juice mark cleared; then it leaves the list (the dsList2RemoveBlock the original inlines). 0 when it is not
// on sale.
int32_t entitySceneControlPinataStoreTakeOffSale(avatar::avatarInst_s* avatar) {
  constexpr uint32_t kMsgOffSale = 320;
  constexpr uint32_t kMsgUnmarked = 371;
  Inst* const store = StoreOf(ActiveSceneGarden());
  ds::dsList2_s* const list = &store->onSale;
  AvatarEntry* const end = EndOnSale(store);
  AvatarEntry* entry = FirstOnSale(store);
  uint32_t index = 0;
  while (entry < end && entry->get() != avatar) {
    ++entry;
    ++index;
  }
  if (entry >= end) {
    return 0;
  }
  if (!IsSessionInPlay()) {
    entitySceneControlPinataStoreMsgAvatarUnmarked_s offSale;
    obj::objMsgInit(&offSale.header, kMsgOffSale);
    app::appScene_s* const owner = avatar->scene;
    offSale.avatar = avatar;
    offSale.scene = owner;
    SendMsg(reinterpret_cast<obj::objInst_s*>(avatar), &offSale.header);
    avatar::avatarInst_s* const listed = *entry;
    entitySceneControlPinataStoreMsgStoreMark_s unmarked;
    obj::objMsgInit(&unmarked.header, kMsgUnmarked);
    unmarked.marked = 0;
    SendMsg(reinterpret_cast<obj::objInst_s*>(listed), &unmarked.header);
    pinatajuice::pinatajuiceNetSyncSendMarked(avatar, 0);
  }
  const uint32_t blockSize = list->blockSize;
  uint8_t* const block = list->base.get() + blockSize * index;
  uint8_t* const last = list->top.get() - blockSize;
  if (block < last) {
    std::memmove(block, block + blockSize, static_cast<std::size_t>(last - block));
  }
  uint8_t* const top = list->top;
  const uint32_t step = list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFFu);
  list->top = top - step;
  return 1;
}
DETIP_NATIVE(sub_8240A310, entitySceneControlPinataStoreTakeOffSale);

// The store's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataStoreInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataStore, entitySceneControlPinataStoreClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataStore), serialise::SerialiseFuncOf<entitySceneControlPinataStoreInst_s, entitySceneControlPinataStoreInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
