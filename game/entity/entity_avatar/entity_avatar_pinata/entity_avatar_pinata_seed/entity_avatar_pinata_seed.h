#pragma once

// entity_avatar_pinata_seed, native: the seed's functions by the source file they mirror, each marked with its guest
// symbol where it is defined. A seed is an avatar::avatarInst_s; its own part is SeedOf(avatar).
//
// Native only and unmarked:
// - entityAvatarPinataSeedInstall, which puts the class's getter on the native object factory, its _Serialise on its
//   node type and entityAvatarPinataSeedEaten on the save's function addresses.
// - entityAvatarPinataSeedGetFoodSourceState and entityAvatarPinataSeedDisableFoodSource, the food source's flag read
//   and cleared (inlined in the original), so the net sync files need no scene structures.
// - The accessors other modules declare for the seed's fields (entity_avatar_pinata_bag_pending.h's,
//   entity_avatar_pinata_bifplant_pending.h's and entity_strategy_pending_id04.h's), which the original writes inline;
//   they are defined with the class (entity_avatar_pinata_seed.cpp).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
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

// entity_avatar_pinata_seed.cpp
void _entityAvatarPinataSeedInstDestruct(avatar::avatarInst_s* seed);
void _entityAvatarPinataSeedLoadBundlesForPlant(avatar::avatarInst_s* seed, uint32_t forceSync);
uint32_t _entityAvatarPinataSeedCanSeed(avatar::avatarInst_s* seed);
void entityAvatarPinataSeedSetInitialActionLaunch(avatar::avatarInst_s* seed, const support::supportPinataAvatarSeedLaunchData_s* launch, uint32_t kind, const ml::mlVec* velocity);
void entityAvatarPinataSeedSetInitialActionPlant(avatar::avatarInst_s* seed, const ml::mlVec* velocity);
void entityAvatarPinataSeedSetActionPlant(avatar::avatarInst_s* seed);
void entityAvatarPinataSeedEaten(avatar::avatarInst_s* seed, avatar::avatarInst_s* eater);
void entityAvatarPinataSeedCreateFoodSource(avatar::avatarInst_s* seed, app::appScene_s* scene);
void _entityAvatarPinataSeedUnSquash(avatar::avatarInst_s* seed);
void entityAvatarPinataSeedSendDropped(avatar::avatarInst_s* seed);
void entityAvatarPinataSeed_meRandomiseSize(avatar::avatarInst_s* seed, float time);
int32_t entityAvatarPinataSeedInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* seed);
int32_t entityAvatarPinataSeedBigBrotherSaysYes(avatar::avatarInst_s* seed, int32_t plantTag, uint32_t a);
uint32_t _entityAvatarPinataSeedInstConstruct(avatar::avatarInst_s* seed, const obj::objParams_s* params, int32_t loading);
void _entityAvatarPinataSeedSetMode(avatar::avatarInst_s* seed, int32_t mode);
uint32_t entityAvatarPinataSeedCanBePlanted(avatar::avatarInst_s* seed, app::appScene_s* scene);

void entityAvatarPinataSeedInstall();
void entityAvatarPinataSeedGetFoodSourceState(const avatar::avatarInst_s* seed, uint32_t* has, uint32_t* enabled);
void entityAvatarPinataSeedDisableFoodSource(avatar::avatarInst_s* seed);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_class.cpp
void entityAvatarPinataSeed_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataSeedClassFuncGet();
void entityAvatarPinataSeedClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_donetsync.cpp
uint32_t _entityAvatarPinataSeedDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataSeedDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataSeedDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataSeedDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_dov2netsync.cpp
uint32_t _entityAvatarPinataSeedDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataSeedDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataSeedDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataSeedDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataSeedDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_message.cpp
void entityAvatarPinataSeed_meHandleSetOwnerMsg(avatar::avatarInst_s* seed, obj::objMsg_s* msg);
uint32_t _entityAvatarPinataSeedMessageHandler(avatar::avatarInst_s* seed, obj::objMsg_s* msg);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_netsync.cpp
uint32_t _entityAvatarPinataSeedNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataSeedNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataSeedNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataSeedNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataSeedNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataSeedNetSyncSendSelfSeed(avatar::avatarInst_s* seed);
void entityAvatarPinataSeedNetSyncSendPlant(avatar::avatarInst_s* seed);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_tick.cpp
void _entityAvatarPinataSeedInstTick(avatar::avatarInst_s* seed);

// The seed's fields other modules write inline: the bag's mode (+3792, the wanted mode), growth (+3796, the next wanted
// mode), from shop flag (+3888) and seed hole (+5272); the plant's mode (+3792), seed hole (+5272) and
// shouldNotifyAnimalsOnRest (+5276, cleared by the seed drops); GoMining's wanted mode (+3792).
int32_t* entityAvatarPinataSeedGetMode(avatar::avatarInst_s* seed);
int32_t* entityAvatarPinataSeedGetGrowth(avatar::avatarInst_s* seed);
uint32_t* entityAvatarPinataSeedGetFromShop(avatar::avatarInst_s* seed);
Ptr<avatar::avatarInst_s>* entityAvatarPinataSeedGetHole(avatar::avatarInst_s* seed);
Ptr<avatar::avatarInst_s>* entityAvatarPinataSeedGetSeedHole(avatar::avatarInst_s* seed);
uint32_t* entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(avatar::avatarInst_s* seed);
int32_t* entityAvatarPinataSeedWantedMode(avatar::avatarInst_s* seed);

}  // namespace detip::native::entity
