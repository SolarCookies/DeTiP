// entity_scenecontrol_pinata_statusbar, native: the pinata status bar scene controller (a line of text with its fades
// and colours), and the store's net sync and purchase messages that stage 1 keeps in the same file: the store's items
// sent with its create message and its updates, and the purchases a cursor or a marker asks the host for.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_statusbar.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_store.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataStatusBarInst_s;
using Params = entitySceneControlPinataStatusBarParams_s;
using StoreParams = entitySceneControlPinataStoreNetSyncCreateParams_s;


// The node type of a colour.
constexpr uint32_t kNodeColour = 1016;

// The bits of a game id packed after a message's head.
constexpr uint32_t kGameIdBits = 21;

// The store item kind 21 is looked up as 35.
constexpr int32_t kItemKindAlias = 21;
constexpr int32_t kItemKindAliased = 35;

// The live messages of the store's purchases and updates.
constexpr uint32_t kMsgCursorPurchase = 477;
constexpr uint32_t kMsgCursorPurchaseReply = 478;
constexpr uint32_t kMsgStoreUpdate = 479;
constexpr uint32_t kMsgMarkerPurchase = 480;
constexpr uint32_t kMsgMarkerPurchaseReply = 481;

net::netPackInst_s* BoolPack() {
  return net::netPackPinataGetPack(net::kPinataPackBool);
}

net::netPackInst_s* KindPack() {
  return net::netPackPinataGetPack(net::kPinataPackStoreKind);
}

net::netPackInst_s* ItemPack() {
  return net::netPackPinataGetPack(net::kPinataPackByte);
}

net::netPackInst_s* CountPack() {
  return net::netPackPinataGetPack(net::kPinataPackStoreCount);
}

uint8_t* AsBuffer(void* buffer) {
  return static_cast<uint8_t*>(buffer);
}

// The store slot at a block of its list.
entitySceneControlPinataStoreSlot_s* SlotAt(uint8_t* block) {
  return reinterpret_cast<entitySceneControlPinataStoreSlot_s*>(block);
}

// The store slot of the pinata class `kind` (21 counts as 35), null when the store has none.
entitySceneControlPinataStoreSlot_s* StoreSlotOfClass(entitySceneControlPinataStoreInst_s* store, int32_t kind) {
  if (kind == kItemKindAlias) {
    kind = kItemKindAliased;
  }
  ds::dsList2_s* const items = &store->slotList;
  for (uint8_t* entry = items->base; entry < items->top.get(); entry += items->blockSize) {
    if (kind == SlotAt(entry)->slotClass) {
      return SlotAt(entry);
    }
  }
  return nullptr;
}

// A cursor message (`id`) to the session's group while it has started: the cursor's box (a signed byte) then the
// avatar's game id.
void SendCursorMessage(int8_t box, avatar::avatarInst_s* avatar, uint32_t id) {
  uint8_t* const buffer = AsBuffer(live::meLiveMsgsInstGetDataBuffer(1));
  const int32_t value = box;
  net::netPackInstCompressTo(net::liveMsgsGetCursorBoxPack(), buffer, &value, 0, 0);
  const uint32_t bits = net::netPackInstGetFirstEntryBits(net::liveMsgsGetCursorBoxPack());
  net::netPackCommonAvatarTo(buffer, &actor::AsObj(avatar)->_id.complete, bits, 1);
  live::liveSessionInst_s* const session = live::liveSessionsGetGameSession();
  if (session != nullptr && SessionStarted(session)) {
    live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, id, kLiveChannelGame, nullptr, buffer, bits + kGameIdBits, 0);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}

// The purchase reply's head: the box (sign extended) and whether it went through. The bits used.
uint32_t PackPurchaseReply(uint8_t* buffer, uint8_t box, bool accepted) {
  int32_t value = static_cast<int8_t>(box);
  net::netPackInstCompressTo(net::liveMsgsGetCursorBoxPack(), buffer, &value, 0, 0);
  const uint32_t bits = net::netPackInstGetFirstEntryBits(net::liveMsgsGetCursorBoxPack());
  value = accepted ? 1 : 0;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0, bits);
  return bits + net::netPackInstGetFirstEntryBits(BoolPack());
}

// meGetSize(sizeInfo): an instance and its parameters (480 and 464 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_82407410, meGetSize);

// entitySceneControlPinataStatusBar_meInstConstruct(inst, params, isSerialising): the box's title address fetched
// (asked again until it comes), and a fresh bar: its colours, its text from the parameters, mode 0, a fade in and out
// of 1.5 seconds and a wait of 5. Always 1.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  constexpr ml::mlColour_s kColour = {0x00, 0x00, 0xFF, 0xFF};            // 0x820E8FEC
  constexpr ml::mlColour_s kDropShadowColour = {0x00, 0x00, 0x20, 0xFF};  // 0x820E9008
  constexpr float kFade = 1.5f;                                           // 0x820F5AA8
  constexpr float kWait = 5.0f;                                           // 0x820E6E90
  while (platform::online::GetTitleXnAddr(&inst->titleAddress) == 0) {
  }
  if (isSerialising != 0) {
    return 1;
  }
  inst->colour = kColour;
  inst->dropShadowColour = kDropShadowColour;
  CopyName(inst->visibleString, params->text);
  inst->mode = 0;
  inst->fadeIn = kFade;
  inst->wait = kWait;
  inst->fadeOut = kFade;
  return 1;
}
DETIP_NATIVE(sub_824074C0, meInstConstruct);

}  // namespace

// entitySceneControlPinataStatusBarClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataStatusBarClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = kSceneControlTick;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_82407428, entitySceneControlPinataStatusBarClassFuncGet);

// entitySceneControlPinataStatusBarInst_Serialise(stream, inst): the instance (480 bytes on the guest): visibleString,
// mode, fadeIn, wait, fadeOut, colour, dropShadowColour.
int32_t entitySceneControlPinataStatusBarInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  serialise::RWString(stream, inst->visibleString, kStatusBarTextSize, "visibleString");
  serialise::RWInt(stream, &inst->mode, "mode");
  serialise::RWFloat(stream, &inst->fadeIn, "fadeIn");
  serialise::RWFloat(stream, &inst->wait, "wait");
  serialise::RWFloat(stream, &inst->fadeOut, "fadeOut");
  serialise::RWStructure(stream, &inst->colour, "colour", kNodeColour, 1, ml::mlColour_Serialise);
  serialise::RWStructure(stream, &inst->dropShadowColour, "dropShadowColour", kNodeColour, 1, ml::mlColour_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82407568, entitySceneControlPinataStatusBarInst_Serialise);

// entitySceneControlPinataStoreNetSyncGetCreateSize(inst): the create message's bits: the store's items times the bits
// of an item, and the count's.
uint32_t entitySceneControlPinataStoreNetSyncGetCreateSize(const obj::objInst_s* inst) {
  auto* const store = reinterpret_cast<entitySceneControlPinataStoreInst_s*>(const_cast<obj::objInst_s*>(inst));
  const uint32_t items = store->slotList.listSize;
  return items * net::netPackInstGetSizeInBits(ItemPack()) + net::netPackInstGetSizeInBits(CountPack());
}
DETIP_NATIVE(sub_824077C8, entitySceneControlPinataStoreNetSyncGetCreateSize);

// entitySceneControlPinataStoreNetSyncGetCreateParamsSize(params): the create message's parameters (120 bytes on the
// guest).
uint32_t entitySceneControlPinataStoreNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(StoreParams));
}
DETIP_NATIVE(sub_824077E8, entitySceneControlPinataStoreNetSyncGetCreateParamsSize);

// entitySceneControlPinataStoreNetSyncPackCreate(inst, buffer, bit): the store's items' tags packed after room for
// their count, which goes first.
void entitySceneControlPinataStoreNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bit) {
  ds::dsList2_s* const items = &reinterpret_cast<entitySceneControlPinataStoreInst_s*>(inst)->slotList;
  uint8_t* const first = items->base;
  uint8_t* const end = items->top;
  const uint32_t start = *bit;
  *bit = start + net::netPackInstGetSizeInBits(CountPack());
  uint32_t count = 0;
  if (first < end) {
    count = static_cast<uint32_t>(end - first - 1) / items->blockSize + 1;
    for (uint8_t* item = first; item < end; item += items->blockSize) {
      const uint32_t value = SlotAt(item)->itemCount;
      net::netPackInstCompressTo(ItemPack(), buffer, &value, 0, *bit);
      *bit += net::netPackInstGetSizeInBits(ItemPack());
    }
  }
  net::netPackInstCompressTo(CountPack(), buffer, &count, 0, start);
}
DETIP_NATIVE(sub_824077F0, entitySceneControlPinataStoreNetSyncPackCreate);

// entitySceneControlPinataStoreNetSyncUnpackCreate(inst, params, buffer, bit): the items' count and tags unpacked into
// the create parameters. Retail trusts the count: more than 16 runs past the tags.
void entitySceneControlPinataStoreNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bit) {
  StoreParams* const store = reinterpret_cast<StoreParams*>(params);
  net::netPackInstCompressFrom(CountPack(), buffer, &store->count, 0, *bit);
  *bit += net::netPackInstGetSizeInBits(CountPack());
  if (store->count == 0) {
    return;
  }
  for (uint32_t i = 0; i < store->count; ++i) {
    net::netPackInstCompressFrom(ItemPack(), buffer, &store->tags[i], 0, *bit);
    *bit += net::netPackInstGetSizeInBits(ItemPack());
  }
}
DETIP_NATIVE(sub_824078A0, entitySceneControlPinataStoreNetSyncUnpackCreate);

// entitySceneControlPinataStoreNetSyncCreateExecute(scene, params): the store made from the net: its asset id set in
// the parameters, the controller created, and each tag written into the store's item of that slot's kind (21 counts
// as 35). Retail writes to guest address 4 for a kind the store lacks; natively that tag is dropped. The controller.
obj::objInst_s* entitySceneControlPinataStoreNetSyncCreateExecute(obj::objInst_s* scene, obj::objNetSyncCreateParams_s* params) {
  StoreParams* const create = reinterpret_cast<StoreParams*>(params);
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag("aid_objparams_pinata_scenecontrol_store", aid);
  CopyAssetId(create->base.objParamsAid, aid);
  obj::objInst_s* const inst = scene::_sceneControlNetSyncCreateExecute(scene, params);
  if (inst == nullptr || create->count == 0) {
    return inst;
  }
  auto* const store = reinterpret_cast<entitySceneControlPinataStoreInst_s*>(inst);
  for (uint32_t i = 0; i < create->count; ++i) {
    ds::dsList2_s* const items = &store->slotList;
    const int32_t kind = SlotAt(items->base.get() + items->blockSize * i)->slotClass;
    entitySceneControlPinataStoreSlot_s* const item = StoreSlotOfClass(store, kind);
    if (item != nullptr) {
      item->itemCount = create->tags[i];
    }
  }
  return inst;
}
DETIP_NATIVE(sub_82407948, entitySceneControlPinataStoreNetSyncCreateExecute);

// The store's purchase reply (sub_82408160)(msg, size): the cursor and whether the purchase went through unpacked;
// the cursor's marker stops waiting and recoils on success, else the access denied sound plays.
void entitySceneControlPinataStore_meHandlePurchaseReply(live::liveMsg_s* msg, uint32_t size) {
  cursor::cursorInst_s* cursor = nullptr;
  uint32_t accepted = 0;
  uint8_t* const buffer = AsBuffer(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  const uint32_t bit = cursor::cursorNetSyncCompressCursorAndSceneFrom(buffer, 0, &cursor);
  net::netPackPinataCompressBoolFrom(buffer, &accepted, bit);
  cursor::cursorInst_s* const replied = cursor;
  if (replied != nullptr) {
    cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(replied), 0, 0);
    if (accepted != 0) {
      cursor::cursorMarkerRecoil(cursor::cursorInstGetMarker(replied), 1, 0);
    } else {
      player::mePlayAccessDeniedSound();
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82408160, entitySceneControlPinataStore_meHandlePurchaseReply);

// The marker's purchase request (sub_82408240)(marker, avatar): message 480 with the box of the marker's cursor and
// the avatar bought; the marker waits for the reply.
void entitySceneControlPinataStore_meSendMarkerPurchase(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar) {
  SendCursorMessage(static_cast<int8_t>(cursor::cursorInstGetBox(cursor::cursorMarkerGetCursor(marker))), avatar, kMsgMarkerPurchase);
  cursor::cursorMarkerSetWaitingForLiveReply(marker, 1, 0);
}
DETIP_NATIVE(sub_82408240, entitySceneControlPinataStore_meSendMarkerPurchase);

// The cursor's purchase request (sub_82407DB8)(cursor, avatar): message 477 with the cursor's box and the avatar
// bought; the cursor's marker waits for the reply.
void entitySceneControlPinataStore_meSendCursorPurchase(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  SendCursorMessage(static_cast<int8_t>(cursor::cursorInstGetBox(cursor)), avatar, kMsgCursorPurchase);
  cursor::cursorMarkerSetWaitingForLiveReply(cursor::cursorInstGetMarker(cursor), 1, 0);
}
DETIP_NATIVE(sub_82407DB8, entitySceneControlPinataStore_meSendCursorPurchase);

// entitySceneControlPinataStoreNetSyncSendUpdate(inst) (name proposed): the store items changed since the last update
// packed, kind and tag, after their count, and sent to every connected box (message 479); their flags cleared.
void entitySceneControlPinataStoreNetSyncSendUpdate(entitySceneControlPinataStoreInst_s* inst) {
  uint8_t* const buffer = AsBuffer(live::meLiveMsgsInstGetDataBuffer(1));
  ds::dsList2_s* const items = &inst->slotList;
  uint8_t* const end = items->top;
  uint32_t bit = net::netPackInstGetSizeInBits(CountPack());
  uint32_t count = 0;
  for (uint8_t* entry = items->base; entry < end; entry += items->blockSize) {
    entitySceneControlPinataStoreSlot_s* const item = SlotAt(entry);
    if (item->changed == 0) {
      continue;
    }
    int32_t value = item->slotClass;
    net::netPackInstCompressTo(KindPack(), buffer, &value, 0, bit);
    value = static_cast<int32_t>(item->itemCount);
    bit += net::netPackInstGetFirstEntryBits(KindPack());
    net::netPackInstCompressTo(ItemPack(), buffer, &value, 0, bit);
    ++count;
    item->changed = 0;
    bit += net::netPackInstGetSizeInBits(ItemPack());
  }
  net::netPackInstCompressTo(CountPack(), buffer, &count, 0, 0);
  SendToSessionMembers(kMsgStoreUpdate, buffer, bit);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82407A70, entitySceneControlPinataStoreNetSyncSendUpdate);

// entitySceneControlPinataStoreNetSyncHandleUpdate(msg, size) (name proposed): a store update from the host: each
// item's kind and tag unpacked, the tag written into the garden store's item of that kind (retail writes to guest
// address 4 for a kind the store lacks; natively that tag is dropped). Nothing without a garden store.
void entitySceneControlPinataStoreNetSyncHandleUpdate(live::liveMsg_s* msg, uint32_t size) {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr || garden::gardenMainGetStore(garden) == nullptr) {
    return;
  }
  uint32_t kind = 0;
  uint32_t tag = 0;
  uint8_t* const buffer = AsBuffer(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  net::netPackInstCompressFrom(CountPack(), buffer, &kind, 0, 0);
  uint32_t bit = net::netPackInstGetSizeInBits(CountPack());
  for (uint32_t left = kind; left != 0; --left) {
    net::netPackInstCompressFrom(KindPack(), buffer, &kind, 0, bit);
    bit += net::netPackInstGetFirstEntryBits(KindPack());
    net::netPackInstCompressFrom(ItemPack(), buffer, &tag, 0, bit);
    entitySceneControlPinataStoreSlot_s* const item = StoreSlotOfClass(garden::gardenMainGetStore(garden), static_cast<int32_t>(kind));
    bit += net::netPackInstGetSizeInBits(ItemPack());
    if (item != nullptr) {
      item->itemCount = tag;
    }
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82407C50, entitySceneControlPinataStoreNetSyncHandleUpdate);

// entitySceneControlPinataStore_meHandleCursorPurchase(msg, size) (name proposed): the host's side of a cursor's
// purchase (message 477): the cursor and the avatar unpacked; when the store has room and takes the avatar's tag the
// cursor's marker drops it and the avatar is packed into the store (the store's list refreshed when its scene is up).
// The reply (478) to the cursor's box says whether it was packed. Retail reads the box of a missing cursor from guest
// address 172; natively no cursor sends no reply.
void entitySceneControlPinataStore_meHandleCursorPurchase(live::liveMsg_s* msg, uint32_t size) {
  cursor::cursorInst_s* cursorAt = nullptr;
  obj::gameIdComplete_s gameId{};
  uint8_t* const buffer = AsBuffer(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  const uint32_t bit = cursor::cursorNetSyncCompressCursorAndSceneFrom(buffer, 0, &cursorAt);
  net::netPackCommonAvatarFrom(buffer, &gameId, bit, 1);
  avatar::avatarInst_s* const avatar = game::gameIdFindOwner(&gameId, 1, 1);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  cursor::cursorInst_s* const cursor = cursorAt;
  bool packed = false;
  if (cursor != nullptr && avatar != nullptr && entitySceneControlPinataStoreGetStoreFull() == 0 && entitySceneControlPinataStoreCanPackTag(avatar->_pinata.tag, 0) != 0) {
    cursor::cursorMarkerDrop(cursor::cursorInstGetMarker(cursor), 1);
    if (entitySceneControlPinataStorePackAvatar(avatar, 1) != 0) {
      packed = true;
      if (ui::uiStore_s* const store = ui::StoreOpen(); store != nullptr) {
        ui::Store__PopulateList(store);
      }
    }
  }
  uint8_t* const reply = AsBuffer(live::meLiveMsgsInstGetDataBuffer(1));
  if (cursor != nullptr) {
    const uint8_t box = cursor::cursorInstGetBox(cursor);
    const uint32_t bits = PackPurchaseReply(reply, box, packed);
    SendToBox(cursor::cursorInstGetBox(cursor), kMsgCursorPurchaseReply, reply, bits);
  }
  live::meLiveMsgsInstReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_82407ED8, entitySceneControlPinataStore_meHandleCursorPurchase);

// entitySceneControlPinataStore_meHandleMarkerPurchase(msg, size) (name proposed): the host's side of a marker's
// purchase (message 480): the box's session key and the avatar unpacked; when the store is free (interaction state -2)
// it becomes that box's. The reply (481) to the box says whether it was, with the avatar when it was.
void entitySceneControlPinataStore_meHandleMarkerPurchase(live::liveMsg_s* msg, uint32_t size) {
  constexpr int8_t kStoreFree = -2;
  uint8_t keyAt[4] = {};
  obj::gameIdComplete_s gameId{};
  uint8_t* const buffer = AsBuffer(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0, size);
  const uint32_t bit = net::netPackCommonCompressSessionKeyFrom(buffer, keyAt, 0);
  net::netPackCommonAvatarFrom(buffer, &gameId, bit, 1);
  avatar::avatarInst_s* const avatar = game::gameIdFindOwner(&gameId, 1, 1);
  const uint8_t key = keyAt[0];
  bool taken = false;
  if (avatar != nullptr && static_cast<int8_t>(entitySceneControlPinataStoreGetInteractionState()) == kStoreFree) {
    taken = true;
    entitySceneControlPinataStoreSetInteractionState(key);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  uint8_t* const reply = AsBuffer(live::meLiveMsgsInstGetDataBuffer(1));
  uint32_t bits = PackPurchaseReply(reply, key, taken);
  if (taken) {
    net::netPackCommonAvatarTo(reply, &actor::AsObj(avatar)->_id.complete, bits, 1);
    bits += kGameIdBits;
  }
  SendToBox(key, kMsgMarkerPurchaseReply, reply, bits);
  live::meLiveMsgsInstReleaseDataBuffer(reply);
}
DETIP_NATIVE(sub_82408360, entitySceneControlPinataStore_meHandleMarkerPurchase);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataStatusBarInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataStatusBar, entitySceneControlPinataStatusBarClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataStatusBar), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataStatusBarInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
