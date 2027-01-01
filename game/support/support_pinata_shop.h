#pragma once

// support_pinata_shop, native: the functions of the shop and service files (support_pinata_shop,
// support_pinata_service, their net sync files), support_pinata_permissions (the unlocks and the photo upload),
// support_pinata_xui, support_pinata_challenges and support_pinata_contract that have native versions, by the source
// file they mirror. Each is marked with its guest symbol where it is defined.
//
// The services' state and the photo upload are native allocations made on first use (supportPinataServiceGetWorkspace,
// supportPinataPhotoGetUpload, supportPinataContentGetOpenSlots), standing for the guest's statics.
//
// Functions whose original leaves a value in r3 that no caller reads (the "leaves the original's r3" of stage 1) return
// nothing here. The live message handlers take the message and the bit its data starts at.

#include <cstdint>

#include "game/support/support_pinata_shop_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appMainFileUnit_s;
struct appMainFileSubUnit_s;
struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMarker_s;

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::obj {

struct gameIdComplete_s;

}  // namespace detip::native::obj

namespace detip::native::support {

struct supportPinataWishingWellParams_s;  // the wishing well's params (support_pinata_sweet_types.h)

// support_pinata_shop.cpp
supportPinataServiceWorkspace_s* supportPinataServiceGetWorkspace();  // native only: the services' statics
int8_t* supportPinataServiceGetSlotKeys();
void supportPinataShopInit();
uint32_t supportPinataShopPushItemOnList(avatar::avatarInst_s* avatar, int32_t data, uint32_t service, uint32_t limited);
uint32_t supportPinataShopPopItemFromList(supportPinataShopItem_s* item, uint32_t service);
uint32_t supportPinataShopDeleteItemFromList(avatar::avatarInst_s* avatar, int32_t* data, uint32_t service);
void supportPinataShopDeleteItemsOnListFromGarden(uint32_t service);
void supportPinataShopGiveItemsOnListToGarden(uint32_t give, uint32_t service, uint32_t user);
uint32_t supportPinataShop_mePackShopState(uint8_t* buffer);
avatar::avatarInst_s* supportPinataShopPlaceItem(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t service, uint32_t ask, int32_t data);
void supportPinataShopSetMarkedForSale(avatar::avatarInst_s* avatar, uint32_t marked);
uint32_t supportPinataShopCanItemReallyBeMarkedForSale(avatar::avatarInst_s* avatar);
int32_t supportPinataShopCanItemReallyBeMarkedForCallout(avatar::avatarInst_s* avatar, uint32_t service);
void supportPinataShopMarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t properties);
void supportPinataShopUnmarkAvatarForCallout(avatar::avatarInst_s* avatar, uint32_t properties);
void supportPinataShopUnmarkAllCallout(uint32_t key, uint32_t service);
void supportPinataShopUnMarkItemForDoctorOrTinkerWhileNotInShop(cursor::cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t service);
void supportPinataShopGetShopKeeperIconAid(uint32_t shop, uint8_t* aid);
void supportPinataShop_meSplitListValue(uint32_t service, int32_t* half, int32_t* rest);
void supportPinataShop_meClearPlayersList(app::appScene_s* scene, uint32_t key);
int32_t supportPinataShop_meIsTagAvailableWithList(uint32_t service, avatar::avatarInst_s* avatar);

// support_pinata_shop/support_pinata_shop_netsync.cpp
void supportPinataShopNetSyncRequestPlacement(cursor::cursorInst_s* cursor, uint32_t plantAfterBuy, avatar::avatarInst_s* seedHole);
void meHandlePlaceRequest(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendPlacementReply(uint32_t placed, uint32_t available, avatar::avatarInst_s* inst, uint32_t key);
void meHandlePlaceReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendUndoPlacement(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meHandlePlaceUndo(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendBuyCancel(cursor::cursorInst_s* cursor);
void meHandleBuyCancel(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendBuy(cursor::cursorInst_s* cursor, uint32_t user);
void meHandleBuy(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncRequestMarkupForSale(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meHandleSellRequest(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncReplyMarkupForSale(uint32_t sold, const obj::gameIdComplete_s* id, uint32_t key);
void meHandleSellReply(live::liveMsg_s* msg, uint32_t bit);
void meHandleSellUndo(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendDeleteSell(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar);
void meHandleSellDelete(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendSellCancel(cursor::cursorInst_s* cursor, uint32_t wantAck);
void meHandleSellCancel(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendSell(cursor::cursorInst_s* cursor);
void meHandleSell(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncRequestMarkForCallout(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t properties);
void meHandleMarkForCalloutRequest(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendMarkForCalloutReply(uint32_t key, const obj::gameIdComplete_s* id, uint32_t marked, uint32_t available);
void meHandleMarkForCalloutReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncRequestUnmarkForCallout(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t properties);
void meHandleUnmarkForCalloutRequest(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendUnmarkAllCallout(cursor::cursorInst_s* cursor);
void meHandleUnmarkAllCallout(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendPlaceCarriedItemRequest();
void _supportPinataShopNetSyncHandlePlaceCarriedItemRequest(live::liveMsg_s* msg, uint32_t bit);
void meSendPlaceCarriedItemReply(uint32_t key, uint32_t placed, uint32_t available);
void _supportPinataShopNetSyncHandlePlaceCarriedItemReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendMustRemoveItemFromList(uint32_t key, avatar::avatarInst_s* avatar);
void supportPinataShopNetSyncSendSetMarkedForSale(avatar::avatarInst_s* avatar, uint32_t marked);
void meHandleSetMarkedForSale(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(avatar::avatarInst_s* avatar, uint32_t service);
void meHandleRequestUnmarkItemForDoctorOrTinkerWhileNotInShop(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncSendBoughtTotemPiece(int32_t tag);
void supportPinataShopNetSync_meSendTotemPiece(uint32_t piece, uint32_t slot);
void meHandleBoughtTotemPiece(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSync_meSendRemoveCalloutItem(uint32_t key, avatar::avatarInst_s* avatar);
void supportPinataShopNetSync_meHandleRemoveCalloutItem(live::liveMsg_s* msg, uint32_t bit);
uint32_t meShopNetSyncMsgHandler(const void* user, live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncRollbackForUser(uint32_t key);
void meBuyItemPatchupCallback(avatar::avatarInst_s* inst, const obj::gameIdComplete_s* id, void* userData);
void meShowGardenFullMessage(cursor::cursorMarker_s* marker, uint32_t service);

// support_pinata_shop/support_pinata_shop_netsync/support_pinata_shop_netsync_helpers.cpp
void supportPinataShopNetSyncHelpersSendQuote(uint32_t key, uint32_t service, uint32_t price, avatar::avatarInst_s* avatar);
void _supportPinataShopNetSyncHelpersHandleQuote(live::liveMsg_s* msg, uint32_t bit);
void meSendQuoteReply(uint32_t service, uint32_t accepted);
void _supportPinataShopNetSyncHelpersHandleQuoteReply(live::liveMsg_s* msg, uint32_t bit);
void meLaunchQuotePip(uint32_t service, uint32_t price, avatar::avatarInst_s* avatar);
void mePipFinishedCallBack(const uint32_t* context);

// support_pinata_shop/support_pinata_shop_netsync/support_pinata_shop_netsync_petshop.cpp
void supportPinataShopNetSyncPetShopSendBuyAccessoryRequest(avatar::avatarInst_s* actor, int32_t tag, uint32_t colour);
void _supportPinataShopNetSyncPetShopHandleBuyAccessoryRequest(live::liveMsg_s* msg, uint32_t bit);
uint32_t supportPinataShopNetSyncPetShop_meBuyAccessory(avatar::avatarInst_s* actor, int32_t tag, uint32_t colour, uint32_t* available);
void _supportPinataShopNetSyncPetShopSendBuyAccessoryReply(uint32_t key, uint32_t bought, uint32_t available);
void _supportPinataShopNetSyncPetShopHandleBuyAccessoryReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncPetShopSendSellAccessoryRequest(avatar::avatarInst_s* actor, int32_t tag, int32_t price);
void _supportPinataShopNetSyncPetShopHandleSellAccessoryRequest(live::liveMsg_s* msg, uint32_t bit);
void _supportPinataShopNetSyncPetShopSendSellAccessoryReply(uint32_t key, uint32_t sold);
void _supportPinataShopNetSyncPetShopHandleSellAccessoryReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataShopNetSyncPetShopSendSwapAccessoryRequest(avatar::avatarInst_s* actor, int32_t oldTag, int32_t newTag, uint32_t price);
void _supportPinataShopNetSyncPetShopHandleSwapAccessoryRequest(live::liveMsg_s* msg, uint32_t bit);
void _supportPinataShopNetSyncPetShopSendSwapAccessoryReply(uint32_t key, uint32_t swapped);
void _supportPinataShopNetSyncPetShopHandleSwapAccessoryReply(live::liveMsg_s* msg, uint32_t bit);

// support_pinata_service.cpp
uint32_t supportPinataService_meGetLocalSlot();
uint32_t supportPinataService_meFindShop(uint32_t key);
void supportPinataService_meLeaveTutorialCount(uint32_t service);
void supportPinataService_meSetSlotKey(uint32_t service, uint32_t key);
void supportPinataServiceSetServiceInUse(uint32_t fromShop, uint32_t service, uint32_t key);
uint32_t supportPinataServiceIsAnyPlayerInShop();
uint32_t supportPinataServiceKillShopScene(uint32_t user);
void supportPinataService_meLeaveService(uint32_t a, uint32_t popScene, uint32_t key);
void supportPinataServiceLeavingShop(uint32_t service, uint32_t key, uint32_t user);
void supportPinataServiceClientHandleBeingKickedFromShop(uint32_t service, uint32_t key);

// support_pinata_service/support_pinata_service_netsync.cpp
void supportPinataServiceNetSyncSendListUpdate(uint32_t service);
void meHandleListUpdate(live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSyncRequestUseService(uint32_t service);
void supportPinataServiceNetSync_meHandleUseRequest(live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSync_meSendUseReply(uint32_t key, uint32_t service, uint32_t granted);
void supportPinataServiceNetSync_meHandleUseReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSyncSendServiceUseDone(uint32_t key, uint32_t user, uint32_t service);
void meHandleServiceUseDone(live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSync_meSendKickUser(uint32_t key, uint32_t service);
void supportPinataServiceNetSyncHandleKickUser(live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSyncSendShortcutRequest(cursor::cursorInst_s* cursor, uint32_t service);
void meHandleUseRequest(live::liveMsg_s* msg, uint32_t bit);
void meSendServiceUseReply(uint32_t key, uint32_t granted);
void meHandleUseReply(live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSync_meRequestCrate();
void meHandleShortcutRequest(live::liveMsg_s* msg, uint32_t bit, uint32_t key);
void meHandleShortcutReply(live::liveMsg_s* msg, uint32_t bit);
uint32_t meServiceNetSyncMsgHandler(const void* user, live::liveMsg_s* msg, uint32_t bit);
void supportPinataServiceNetSyncUserLeft(uint32_t key);
void supportPinataServiceNetSync_meShowServiceInUse(uint32_t service);

// support_pinata_permissions.cpp
supportPinataPhotoUpload_s* supportPinataPhotoGetUpload();                  // native only: the upload at 0x82BF70F8
supportPinataContentOpenSlot_s* supportPinataContentGetOpenSlots();         // native only: the slots at 0x82BF614C
uint32_t supportPinataPermissions_meIsInstClassUnlocked(avatar::avatarInst_s* inst);
int32_t supportPinataPermissions_meIsTagClassUnlocked(int32_t tag);
int32_t supportPinataPermissions_meIsTagUnlocked(int32_t tag);
void supportPinataPhoto_meResetUpload();
void supportPinataPhoto_meQueueUpload(render::renderBuffer_s* pending, render::renderBuffer_s* target);
void supportPinataPhoto_meSetUploadTarget(uint32_t result, uint32_t value);
uint32_t supportPinataPermissions_meCanUseCouchCursor();
void supportPinataPermissions_meSetContentOpen(int32_t open);
uint32_t supportPinataPermissions_meOpenContent(supportPinataPhotoFile_s* file);
void supportPinataPhoto_meBeginUpload(supportPinataPhotoFile_s* file, supportPinataPhotoThumbnailLayout_s* entry, const void* data, uint32_t dataSize, const void* dataB, uint32_t dataSizeB, supportPinataPhotoDoneFunc doneCallback, void* doneArgument);
void supportPinataPhoto_meEndUpload();
void supportPinataPhoto_meOpenPipsScene();
void supportPinataPhoto_meOnPipsDone(void* unused, const char16_t* name, uint64_t id, uint32_t succeeded);
void supportPinataPhoto_meGetPipsAsset(uint32_t stage, uint8_t* aid);
uint32_t supportPinataPhoto_meIsOwnContentName(const char* name);
void supportPinataPhoto_meFreeThumbnailData();
uint32_t supportPinataPhoto_meWriteContent(supportPinataPhotoFile_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile, const supportPinataPhotoThumbnailLayout_s* thumbnail, const void* dataA, const void* dataB);
uint32_t supportPinataPhoto_meSaveCapture(supportPinataPhotoFile_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile);
uint32_t supportPinataPhoto_meSetupThumbnail(supportPinataPhotoThumbnailLayout_s* thumbnail, const supportPinataPhotoCapture_s* capture, uint32_t sizeA, uint32_t sizeB);
uint32_t supportPinataPhoto_meRequestWrite(Ptr<render::renderBuffer_s>* out, const void* header, uint32_t a, uint32_t b, supportPinataPhotoWrittenFunc done);
uint32_t supportPinataPhoto_meRequestRead(Ptr<render::renderBuffer_s>* out, const void* header, uint32_t a, uint32_t b, supportPinataPhotoWrittenFunc done);
void supportPinataPermissionsLimitSpadeActions(avatar::avatarInst_s* spade, avatar::avatarInst_s* target);
uint32_t supportPinataPhoto_meTickUpload(float seconds);
void supportPinataPhoto_meSetUploadMode(int32_t mode);

// support_pinata_xui/support_pinata_xui.cpp
int32_t supportPinataXui_CXuiImageElement_SetPosX(ui::uiXuiObject_s* element, ml::mlVec pos);
uint32_t CXuiElement_SetBounds(ui::uiXuiObject_s* element, float width, float height);
ui::uiXuiObject_s* supportPinataXui_CXuiImageElement_Create(db::dbTexture_s* texture, ml::mlVec pos, uint32_t centred, float scale, float rotation, ui::uiXuiObject_s* parent);

// support_pinata_xui/support_pinata_xui_live.cpp
float supportPinataAvatarRandomSoundDelay(const supportPinataWishingWellParams_s* params);
void supportPinataAvatarAmbientSoundTick(avatar::avatarInst_s* avatar);
uint32_t supportPinataXUILiveInitNewFrontendSearchListItem(int32_t index, supportPinataSearchListItem_s* item);

// support_pinata_challenges.cpp
void supportPinataChallengesOpenPartyMap(int32_t party, uint32_t challenge, uint32_t player);

// support_pinata_contract.cpp
void meSendCompetitionLobbyDetails();
int32_t supportPinataContractGetContractForHelper(int32_t helper);
int32_t supportPinataContractGetHelperForContract(int32_t contract);

}  // namespace detip::native::support
