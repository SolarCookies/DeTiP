#pragma once

// entity_avatar_pinata_fruit, native: the fruit's functions by the source file they mirror, each marked with its guest
// symbol where it is defined. A fruit is an avatar::avatarInst_s; its own part is FruitOf(avatar).
//
// Native only and unmarked:
// - entityAvatarPinataFruitInstall, which puts the class's getter on the native object factory and its _Serialise on
//   its node type.
// - entityAvatarPinataFruitGetFoodSourceState and entityAvatarPinataFruitDisableFoodSource, the food source's flag read
//   and cleared (inlined in the original), so the net sync files need no scene structures.
// - The accessors other modules declare for the fruit's fields (entity_strategy_pending_id04.h's and
//   support_pinata_sweet_pending.h's), which the original writes inline; they are defined with the class
//   (entity_avatar_pinata_fruit.cpp).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_fruit.cpp
uint32_t _entityAvatarPinataFruitInstConstruct(avatar::avatarInst_s* fruit, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataFruitAttachToTreeCallback(avatar::avatarInst_s* tree, const obj::gameIdComplete_s* id, void* fruit);
void meSetFruitAbilities(avatar::avatarInst_s* fruit, uint32_t handling, uint32_t ripe, uint32_t extra);
int32_t entityAvatarPinataFruitInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* fruit);
void _entityAvatarPinataFruitInstDestruct(avatar::avatarInst_s* fruit);
void _entityAvatarPinataFruitUnSquash(avatar::avatarInst_s* fruit);
void entityAvatarPinataFruitCreateFoodSource(avatar::avatarInst_s* fruit, app::appScene_s* scene);
void entityAvatarPinataFruit_meRestOnFloor(avatar::avatarInst_s* fruit, const ml::mlVec* velocity, uint32_t a, uint32_t b, app::appScene_s* scene);
void _entityAvatarPinataFruitSetMode(avatar::avatarInst_s* fruit, int32_t mode);

void entityAvatarPinataFruitInstall();
void entityAvatarPinataFruitGetFoodSourceState(const avatar::avatarInst_s* fruit, uint32_t* has, uint32_t* enabled);
void entityAvatarPinataFruitDisableFoodSource(avatar::avatarInst_s* fruit);

// entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_class.cpp
void entityAvatarPinataFruit_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataFruitClassFuncGet();
void entityAvatarPinataFruitClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);

// entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_donetsync.cpp
uint32_t _entityAvatarPinataFruitDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataFruitDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFruitDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFruitDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_dov2netsync.cpp
uint32_t _entityAvatarPinataFruitDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
void entityAvatarPinataFruitDOV2NetSyncInitDataTables();
void _entityAvatarPinataFruitDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFruitDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFruitDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_message.cpp
void entityAvatarPinataFruit_meHandleSetOwnerMsg(avatar::avatarInst_s* fruit, obj::objMsg_s* msg);
uint32_t entityAvatarPinataFruit_meHandleImpactMsg(avatar::avatarInst_s* fruit, obj::objMsg_s* msg);
uint32_t _entityAvatarPinataFruitMessageHandler(avatar::avatarInst_s* fruit, obj::objMsg_s* msg);

// entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_netsync.cpp
uint32_t _entityAvatarPinataFruitNetSyncGetCreateSize(const obj::objInst_s* inst);
void entityAvatarPinataFruitNetSyncInitDataTables();
void _entityAvatarPinataFruitNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFruitNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFruitNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataFruitNetSyncSendDropOffTree(avatar::avatarInst_s* fruit, uint32_t dropped);
void entityAvatarPinataFruitNetSyncHandleDropOffTree(avatar::avatarInst_s* fruit, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataFruitNetSyncSendGrown(avatar::avatarInst_s* fruit);

// entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_tick.cpp
void entityAvatarPinataFruit_meReceiveFullSize(avatar::avatarInst_s* fruit, platform::online::liveMsg_s* msg, uint32_t offset);
void _entityAvatarPinataFruitInstTick(avatar::avatarInst_s* fruit);

// The fruit's fields other modules write inline: entity_strategy_pending_id04.h's food source (+3776), wanted mode
// (+3796), maturity (+3832) and dropped flag (+4724), and support_pinata_sweet_pending.h's rest state (+3800, the next
// wanted mode).
Ptr<scene::scenePinataFoodSource_s>* entityAvatarPinataFruitFoodSource(avatar::avatarInst_s* fruit);
int32_t* entityAvatarPinataFruitWantedMode(avatar::avatarInst_s* fruit);
int32_t* entityAvatarPinataFruitMaturity(avatar::avatarInst_s* fruit);
uint32_t* entityAvatarPinataFruitDropped(avatar::avatarInst_s* fruit);
int32_t* entityAvatarPinataFruitGetRestState(avatar::avatarInst_s* fruit);

}  // namespace detip::native::entity
