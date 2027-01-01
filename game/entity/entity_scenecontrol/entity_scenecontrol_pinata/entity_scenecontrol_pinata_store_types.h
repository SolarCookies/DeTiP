#pragma once

// entity_scenecontrol_pinata_store, native: the pinata store scene controller's structures: its instance (240 bytes
// on the guest, as its serialiser gives it), its slots (32 bytes, one per pinata class), their items (24 bytes, a
// packed pinata each), the egg the store makes of four parts, the globals asset's records and the messages it
// answers. Names follow the stage 1 serialisers.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

// The tag of a free item.
inline constexpr int32_t kStoreItemFree = 1;

// entitySceneControlPinataStoreItem_s: a pinata packed into the store (24 bytes on the guest): its tag, its create
// data (sizeInBytes bytes, objNetSyncPackDOV2Create's), its sale value and its juice's tag before a transmute.
struct entitySceneControlPinataStoreItem_s {
  int32_t tag;                 // +0x00 1 when the item is free
  uint32_t specialFlags;       // +0x04
  uint32_t sizeInBytes;        // +0x08
  Ptr<uint8_t> data;           // +0x0C
  int32_t saleValue;           // +0x10
  int32_t tagBeforeTransmute;  // +0x14
};

// entitySceneControlPinataStoreSlot_s: the items of one pinata class (32 bytes on the guest), sorted by tag.
struct entitySceneControlPinataStoreSlot_s {
  int32_t slotClass;           // +0x00 the tag class, 35 for class 21 too
  uint32_t itemCount;          // +0x04 the items that hold a pinata
  ds::dsList2_s itemList;      // +0x08 of entitySceneControlPinataStoreItem_s, the store's numItems of them
  uint32_t changed;            // +0x1C sent with the next update (not saved)
};

// The egg the store makes of the egg item and its three parts ("eggData", 8 bytes): the same record as an egg avatar's
// dino data (entityAvatarPinataEggDino_s, the entity avatar module's), which its serialiser saves.
struct entitySceneControlPinataStoreEggData_s {
  uint32_t colourC;  // +0x00 from the third part
  uint8_t colourA;   // +0x04 from the first part
  uint8_t roll;      // +0x05 a random 1 to 3
  uint8_t colourB;   // +0x06 from the second part
  uint8_t unknown_07;
};

// entitySceneControlPinataStoreInst_s: the store controller.
struct entitySceneControlPinataStoreInst_s {
  scene::sceneControlObjInst_s base;
  uint32_t numStoreSlots;                         // +0xA0
  uint32_t numItems;                              // +0xA4 the items a slot holds
  uint32_t okToSell;                              // +0xA8
  ds::dsList2_s slotList;                         // +0xAC of entitySceneControlPinataStoreSlot_s
  int32_t subState;                               // +0xC0
  ds::dsList2_s onSale;                           // +0xC4 of Ptr<avatar::avatarInst_s>: the avatars on sale
  entitySceneControlPinataStoreEggData_s eggData;  // +0xD8
  uint32_t changed;                               // +0xE0 the store changed and is sent on the next tick
  int8_t interactionState;                        // +0xE4 -2 while closed
  uint8_t unknown_E5[3];
  Ptr<avatar::avatarInst_s> storeAvatar;          // +0xE8 the store's object in the garden
  uint8_t unknown_EC[4];
};

// A record of the store's globals asset (the json's records[i]): its type; type 1 the layout (the slot count and the
// items a slot holds), type 2 the class of the next slot.
struct entitySceneControlPinataStoreGlobalsRecord_s {
  uint32_t type;
  uint32_t value0;  // the slot count, or a slot's class
  uint32_t value1;  // the items a slot holds
};

// entitySceneControlPinataStoreGlobals_s: the store's globals asset (aid_misc_pinata_store_aaaaglobals), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): its records in order. On the console
// each record gave its size (the next followed it) and a record of type 0 ended them; natively the end is not a record.
struct entitySceneControlPinataStoreGlobals_s {
  std::vector<entitySceneControlPinataStoreGlobalsRecord_s> records;
};

// objMsgId_Live_UserLeftSession (128, 8 bytes): the session key of the user who left and whether it was cancelled.
struct entitySceneControlPinataStoreMsgUserLeft_s {
  obj::objMsg_s header;
  int8_t key;
  uint8_t cancelled;
  uint8_t unknown_06[2];
};

// objMsgId_Scene_AvatarRemoved (160, 12 bytes).
struct entitySceneControlPinataStoreMsgAvatarRemoved_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t unknown_08[4];
};

// objMsgId_Pinata_Scene_AvatarUnmarked (320, 12 bytes): the avatar taken off sale and its owner scene.
struct entitySceneControlPinataStoreMsgAvatarUnmarked_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
  Ptr<app::appScene_s> scene;
};

// objMsgId_PinataAvatar_StoreMark (371, 8 bytes).
struct entitySceneControlPinataStoreMsgStoreMark_s {
  obj::objMsg_s header;
  uint32_t marked;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataStoreItem_s) == 24 && sizeof(entitySceneControlPinataStoreSlot_s) == 32 && sizeof(entitySceneControlPinataStoreEggData_s) == 8);
static_assert(sizeof(entitySceneControlPinataStoreInst_s) == 240 && offsetof(entitySceneControlPinataStoreInst_s, slotList) == 0xAC && offsetof(entitySceneControlPinataStoreInst_s, subState) == 0xC0);
static_assert(offsetof(entitySceneControlPinataStoreInst_s, onSale) == 0xC4 && offsetof(entitySceneControlPinataStoreInst_s, eggData) == 0xD8 && offsetof(entitySceneControlPinataStoreInst_s, interactionState) == 0xE4);
static_assert(offsetof(entitySceneControlPinataStoreInst_s, storeAvatar) == 0xE8);
#endif

}  // namespace detip::native::entity::scenecontrol
