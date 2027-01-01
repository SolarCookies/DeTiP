#pragma once

// entity_scenecontrol_pinata_store, native: the pinata store scene controller's functions other modules call (each
// marked with its guest symbol where it is defined).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataStoreClassFuncGet();
int32_t entitySceneControlPinataStoreTryToSellAvatar(avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataStoreHasAvatarsOnSale();
int32_t entitySceneControlPinataStoreIsOnSale(const avatar::avatarInst_s* avatar);
void entitySceneControlPinataStoreSetInteractionState(int32_t state);
uint32_t entitySceneControlPinataStoreGetInteractionState();
void entitySceneControlPinataStoreFreeSlot(entitySceneControlPinataStoreSlot_s* slot, entitySceneControlPinataStoreItem_s* item);
int32_t entitySceneControlPinataStoreInstPtr_Serialise(serialise::serialiseStream_s* stream, Ptr<entitySceneControlPinataStoreInst_s>* pointer);
int32_t entitySceneControlPinataStoreGetStoreFull();
int32_t entitySceneControlPinataStorePackAvatarsOnSale();
avatar::avatarInst_s* entitySceneControlPinataStoreTakeBackLastOnSale();
int32_t entitySceneControlPinataStoreTakeBackAllOnSale();
int32_t entitySceneControlPinataStoreSellItem(entitySceneControlPinataStoreInst_s* store, uint32_t slot, uint32_t item);
int32_t entitySceneControlPinataStorePutOnSale(avatar::avatarInst_s* avatar);
int32_t entitySceneControlPinataStoreCanPackTag(int32_t tag, uint32_t showMessage);
avatar::avatarInst_s* entitySceneControlPinataStoreUnpackAvatar(entitySceneControlPinataStoreInst_s* store, uint32_t slot, uint32_t item, uint32_t player);
int32_t entitySceneControlPinataStorePackAvatar(avatar::avatarInst_s* avatar, uint32_t notify);
int32_t entitySceneControlPinataStoreItem_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreItem_s* item);
int32_t entitySceneControlPinataStoreSlot_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreSlot_s* slot);
int32_t entitySceneControlPinataStoreInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStoreInst_s* inst);
int32_t entitySceneControlPinataStoreNetSyncHandleMessage(void* unused, live::liveMsg_s* msg, uint32_t msgOffset);
int32_t entitySceneControlPinataStoreTakeOffSale(avatar::avatarInst_s* avatar);

// A client cursor's requests to the host (stage 1 file local; the cursor code reaches them).
void meSendSellRequest(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t takeBack);
void meSendTakeBackAll(cursor::cursorInst_s* cursor);
void meSendTakeBack(cursor::cursorInst_s* cursor, uint32_t all);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataStoreInstall();

}  // namespace detip::native::entity::scenecontrol
