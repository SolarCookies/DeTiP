#pragma once

// entity_avatar_pinata_crate, native: the crate's functions, by the source file they mirror (stage 1
// entity_avatar_pinata_crate.cpp is split into its class, inst, mode and serialise files here). Each is marked with its
// guest symbol where it is defined. A crate is an avatar::avatarInst_s; its own part is CrateOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::platform::online {

struct liveMsg_s;
struct netPackInst_s;

}  // namespace detip::native::platform::online

namespace detip::native::entity {

// entity_avatar_pinata_crate_class.cpp
void entityAvatarPinataCrate_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataCrateClassFuncGet();
void entityAvatarPinataCrateClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
uint32_t entityAvatarPinataCrate_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataCrate_meInstDestruct(avatar::avatarInst_s* inst);
void entityAvatarPinataCrate_meInstTick(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCrate_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);

// entity_avatar_pinata_crate_inst.cpp
void entityAvatarPinataCrateInstSetCash(avatar::avatarInst_s* inst, uint32_t cash);
uint32_t entityAvatarPinataCrate_meGetStatsKind(avatar::avatarInst_s* inst);
void entityAvatarPinataCrate_meOnImpact(avatar::avatarInst_s* inst, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
void entityAvatarPinataCrate_meRefreshNameDisplay(avatar::avatarInst_s* inst);
void meEntityAvatarPinataCrateInstSetupInterfaceForReceived(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCrateWarnPlayerOfLowSpace(avatar::avatarInst_s* inst, uint32_t player);
int32_t entityAvatarPinataCrateInstIsRoomToUnpack(avatar::avatarInst_s* inst, uint32_t a, uint32_t player);
void entityAvatarPinataCrateInstCreateMessage(avatar::avatarInst_s* inst, void* data);
void meEntityAvatarPinataCrateBeginTextVerify(avatar::avatarInst_s* inst);
uint32_t meEntityAvatarPinataCrateProcessTextVerify(avatar::avatarInst_s* inst);
void entityAvatarPinataCrateInstFinishedUnpack(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCrateInstSend(avatar::avatarInst_s* crate, uint64_t xuid, const char16_t* gamertag, uint32_t flags);
int32_t entityAvatarPinataCrate_meIsRoomForAnimalsAccessories(avatar::avatarInst_s* inst);

// entity_avatar_pinata_crate_mode.cpp
void _entityAvatarPinataCrateInstSetMode(avatar::avatarInst_s* crate, int32_t mode);
void _entityAvatarPinataCrateDoStuffWhenLoaded(avatar::avatarInst_s* crate);
void entityAvatarPinataCrate_meGiveBonus(avatar::avatarInst_s* crate, int32_t kind);
void entityAvatarPinataCrate_meChooseContents(avatar::avatarInst_s* crate);
void entityAvatarPinataCrate_meSpawnContents(avatar::avatarInst_s* crate);

// entity_avatar_pinata_crate_serialise.cpp
int32_t entityAvatarPinataCrateStorageUnit_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataCrateStorageUnit_s* unit);
int32_t entityAvatarPinataCrateInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
int32_t entityAvatarPinataCrateStorage_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataCrateStorage_s* storage);

// entity_avatar_pinata_crate_storage.cpp
void entityAvatarPinataCrateNetSyncHandleUnpack(avatar::avatarInst_s* inst, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataCrate_meTellCursorMarkers(avatar::avatarInst_s* inst);
void entityAvatarPinataCrateStorageSetupHideAnimals(avatar::avatarInst_s* inst);
void entityAvatarPinataCrateCreateAllThoseThatAreJustParams(avatar::avatarInst_s* inst);
void entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCrateStorageGetUsed(avatar::avatarInst_s* inst);
avatar::avatarInst_s* entityAvatarPinataCrateStorageRemoveLast(avatar::avatarInst_s* inst);
void entityAvatarPinataCrateStorageUndo(avatar::avatarInst_s* inst, uint32_t index);
int32_t entityAvatarPinataCrateStorageGetTag(avatar::avatarInst_s* inst, uint32_t index);
uint32_t entityAvatarPinataCrateStorageTryUnpack(avatar::avatarInst_s* inst, void* parent, uint32_t cashIn, uint32_t* empty, uint32_t player);
void entityAvatarPinataCrateStorageFxEffectDisintegrateCallback(avatar::avatarInst_s* inst, void* data);
entityAvatarPinataCrateStorageUnit_s* meEntityAvatarPinataCrateInstSetupStorage(avatar::avatarInst_s* inst);
avatar::avatarInst_s* meEntityAvatarPinataCrateClearUnit(avatar::avatarInst_s* crate, entityAvatarPinataCrateStorageUnit_s* unit, uint32_t how);
void entityAvatarPinataCrateStorageFree(avatar::avatarInst_s* crate, uint32_t how);
uint32_t entityAvatarPinataCrateStorageTickHideAnimals(avatar::avatarInst_s* crate);
void entityAvatarPinataCrateSendingAvatars(avatar::avatarInst_s* crate);
uint32_t entityAvatarPinataCrateStorageCanAdd(avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar, const obj::objNetSyncCreateParams_s* params, cursor::cursorInst_s* cursor);
uint32_t entityAvatarPinataCrateStorageAdd(avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar, const obj::objNetSyncCreateParams_s* params, cursor::cursorInst_s* cursor);
uint32_t entityAvatarPinataCrateStorageRemove(avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar, uint32_t how);
avatar::avatarInst_s* entityAvatarPinataCrateStorageCreate(avatar::avatarInst_s* crate, uint32_t index, app::appScene_s* scene, uint32_t mark);
void meEntityAvatarPinataCrateTellTargetItsUnpacked(avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar);
uint32_t meEntityAvatarPinataCrateStorageUnpackPests(avatar::avatarInst_s* crate, uint32_t player);

// entity_avatar_pinata_crate_netsync.cpp
void entityAvatarPinataCrateNetsyncInitDataTables();
void _entityAvatarPinataCrateNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataCrateNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataCrateNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataCrateNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataCrateNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataCrateNetSyncSendAvatarPacked(avatar::avatarInst_s* crate, avatar::avatarInst_s* avatar, int32_t tag, uint32_t index);
uint32_t entityAvatarPinataCrateNetSyncHandleAvatarPacked(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataCrateNetSyncSendUnmarked(avatar::avatarInst_s* avatar, avatar::avatarInst_s* crate, int32_t tag, uint32_t index);
uint32_t entityAvatarPinataCrateNetSyncHandleUnmarked(avatar::avatarInst_s* avatar, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataCrateNetSyncHandleRequestSendTo(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataCrateNetSyncSendStorageFlag(avatar::avatarInst_s* crate, uint32_t flag);
void entityAvatarPinataCrateNetSyncSendUnpack(avatar::avatarInst_s* crate);
void entityAvatarPinataCrateNetSyncSendMode(avatar::avatarInst_s* crate);
void entityAvatarPinataCrateNetSyncSendNumItems(avatar::avatarInst_s* crate);
void entityAvatarPinataCrateNetSyncRequestSendTo(avatar::avatarInst_s* crate, uint64_t xuid, const char16_t* gamertag);
uint32_t entityAvatarPinataCrateNetSyncSendMessage(avatar::avatarInst_s* crate);
uint32_t entityAvatarPinataCrateNetSyncHandleMessage(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataCrateNetSyncHandleNumItems(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataCrateNetSyncSendMoneyLevel(avatar::avatarInst_s* crate, uint32_t change);
uint32_t entityAvatarPinataCrateNetSyncHandleMoneyLevel(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);

// The live messages the crate's message handler unpacks itself (native only: the original handles them inline in
// entityAvatarPinataCrate_meInstMessage; they live with the net sync): access denied (219, a flag), the mode (220) and
// the wildcards flag (222). Each returns what the original leaves in r3.
uint32_t entityAvatarPinataCrateNetSyncHandleAccessDenied(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataCrateNetSyncHandleMode(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t entityAvatarPinataCrateNetSyncHandleWildcards(avatar::avatarInst_s* crate, platform::online::liveMsg_s* msg, uint32_t offset);

// The session key a client's unpack message carries (native only: the original reads it inline in
// entityAvatarPinataCrateNetSyncHandleUnpack, which is in the storage file; it lives with the net sync).
uint8_t entityAvatarPinataCrateNetSyncReadUnpackKey(platform::online::liveMsg_s* msg, uint32_t offset);

// The crate's pack instances (native only: the guest's are statics at 0x83DBD760 to 0x83DBD7AF), set up by
// entityAvatarPinataCrateNetsyncInitDataTables: the create's, the money's, the items', the flags' and the mode's.
platform::online::netPackInst_s* entityAvatarPinataCrateGetCreatePack();
platform::online::netPackInst_s* entityAvatarPinataCrateGetMoneyPack();
platform::online::netPackInst_s* entityAvatarPinataCrateGetItemsPack();
platform::online::netPackInst_s* entityAvatarPinataCrateGetFlagsPack();
platform::online::netPackInst_s* entityAvatarPinataCrateGetModePack();

// entity_avatar_pinata_crate_donetsync.cpp
uint32_t _entityAvatarPinataCrateDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataCrateDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataCrateDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataCrateDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataCrateDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataCrateDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _entityAvatarPinataCrateDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_crate_dov2netsync.cpp
void _entityAvatarPinataCrateDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataCrateDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _entityAvatarPinataCrateDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);

// The crate's fields other modules read inline (native only, unmarked; entity_scenecontrol_pinata_store_pending.h
// declares them): its mode (+3776), its units in use (+3820), the avatar of a unit (+3828, 32 bytes a unit) and its
// units (+3824, which that header calls "whether it starts open").
int32_t entityAvatarPinataCrateGetState(const avatar::avatarInst_s* crate);
uint32_t entityAvatarPinataCrateGetPinataCount(const avatar::avatarInst_s* crate);
avatar::avatarInst_s* entityAvatarPinataCrateGetPinata(const avatar::avatarInst_s* crate, uint32_t index);
void entityAvatarPinataCrateSetOpen(avatar::avatarInst_s* crate, uint32_t open);

}  // namespace detip::native::entity
