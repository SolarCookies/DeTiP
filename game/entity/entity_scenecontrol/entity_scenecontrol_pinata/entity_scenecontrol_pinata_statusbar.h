#pragma once

// entity_scenecontrol_pinata_statusbar, native: the pinata status bar scene controller's functions, and the store's
// net sync and purchase messages stage 1 keeps in the same file (each marked with its guest symbol where it is
// defined). The store's class table (entity_scenecontrol_pinata_store) puts the net sync functions in its slots.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_statusbar_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataStatusBarClassFuncGet();
int32_t entitySceneControlPinataStatusBarInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataStatusBarInst_s* inst);

// The store's net sync: the create message's size, its parameters' size, its pack, unpack and execute.
uint32_t entitySceneControlPinataStoreNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t entitySceneControlPinataStoreNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void entitySceneControlPinataStoreNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bit);
void entitySceneControlPinataStoreNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bit);
obj::objInst_s* entitySceneControlPinataStoreNetSyncCreateExecute(obj::objInst_s* scene, obj::objNetSyncCreateParams_s* params);

// The store's live messages: the purchase reply (sub_82408160), the marker's and the cursor's purchase requests
// (sub_82408240, sub_82407DB8), the update sent and handled, and the host's side of both purchases.
void entitySceneControlPinataStore_meHandlePurchaseReply(live::liveMsg_s* msg, uint32_t size);
void entitySceneControlPinataStore_meSendMarkerPurchase(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void entitySceneControlPinataStore_meSendCursorPurchase(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void entitySceneControlPinataStoreNetSyncSendUpdate(entitySceneControlPinataStoreInst_s* inst);
void entitySceneControlPinataStoreNetSyncHandleUpdate(live::liveMsg_s* msg, uint32_t size);
void entitySceneControlPinataStore_meHandleCursorPurchase(live::liveMsg_s* msg, uint32_t size);
void entitySceneControlPinataStore_meHandleMarkerPurchase(live::liveMsg_s* msg, uint32_t size);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataStatusBarInstall();

}  // namespace detip::native::entity::scenecontrol
