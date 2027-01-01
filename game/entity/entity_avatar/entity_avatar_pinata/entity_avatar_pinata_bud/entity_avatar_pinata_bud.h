#pragma once

// entity_avatar_pinata_bud, native: the bud's functions by the source file they mirror, each marked with its guest
// symbol where it is defined. A bud is an avatar::avatarInst_s; its own part is BudOf(avatar).
//
// Native only and unmarked:
// - entityAvatarPinataBudInstall, which puts the class's getter on the native object factory and its _Serialise on its
//   node type.
// - entityAvatarPinataBudGetFoodSourceState and entityAvatarPinataBudDisableFoodSource, the food source's flag read and
//   cleared (inlined in the original), so the net sync files need no scene structures.
// - The accessors bif_pending.h declares for the bud's fields, which the original writes inline; they are defined with
//   the class (entity_avatar_pinata_bud_inst.cpp).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_types.h"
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

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_class.cpp
void entityAvatarPinataBud_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataBudClassFuncGet();
void entityAvatarPinataBudClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_donetsync.cpp
uint32_t entityAvatarPinataBudDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void entityAvatarPinataBudDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataBudDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* entityAvatarPinataBudDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_dov2netsync.cpp
uint32_t entityAvatarPinataBudDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
void entityAvatarPinataBudDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataBudDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* entityAvatarPinataBudDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_inst.cpp
int32_t entityAvatarPinataBudInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* bud);
uint32_t _entityAvatarPinataBudInstConstruct(avatar::avatarInst_s* bud, const obj::objParams_s* params, int32_t loading);
void _entityAvatarPinataBudInstSetMode(avatar::avatarInst_s* avatar, uint32_t mode);
void _entityAvatarPinataBudInstDestruct(avatar::avatarInst_s* bud);
void entityAvatarPinataBudInstSetBudScale(avatar::avatarInst_s* avatar, float scale);
void entityAvatarPinataBudPauseGrowth(avatar::avatarInst_s* avatar, uint32_t paused);
void entityAvatarPinataBudCreateFoodSource(avatar::avatarInst_s* bud, app::appScene_s* scene);
void entityAvatarPinataBudSetInitialActionRestOnFloorEx(avatar::avatarInst_s* inst, uint32_t a, uint32_t b, uint32_t c, app::appScene_s* scene);

void entityAvatarPinataBudInstall();
void entityAvatarPinataBudGetFoodSourceState(const avatar::avatarInst_s* bud, uint32_t* has, uint32_t* enabled);
void entityAvatarPinataBudDisableFoodSource(avatar::avatarInst_s* bud);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_message.cpp
uint32_t _entityAvatarPinataBudMessageHandler(avatar::avatarInst_s* bud, obj::objMsg_s* msg);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_netsync.cpp
uint32_t entityAvatarPinataBudNetSyncGetCreateSize(const obj::objInst_s* inst);
void entityAvatarPinataBudNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataBudNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* entityAvatarPinataBudNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataBudNetSyncSendFx(avatar::avatarInst_s* bud, float scale, const uint64_t* aid);
void entityAvatarPinataBudNetSyncFeedBudAvatarWithParams(avatar::avatarInst_s* bud, const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_bud/entity_avatar_pinata_bud_tick.cpp
void entityAvatarPinataBudReceiveFxMsg(avatar::avatarInst_s* bud, platform::online::liveMsg_s* msg, uint32_t offset);
void _entityAvatarPinataBudInstTick(avatar::avatarInst_s* bud);
void entityAvatarPinataBud_meUpdatePosRot(avatar::avatarInst_s* bud);

// The bud's fields game/bif writes inline (bif_pending.h): its wanted mode (+3784, bif's mode), next wanted mode
// (+3788, bif's mode request), maturity (+3792, bif's current mode), locator (+3796), the avatar it grows on (+3800,
// bif's owner), its bif part (+3804, bif's bud), its anim cycle scale (+4720, bif's bud data) and pause count (+4728).
int32_t* entityAvatarPinataBudGetMode(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataBudGetModeRequest(avatar::avatarInst_s* avatar);
int32_t entityAvatarPinataBudGetCurrentMode(const avatar::avatarInst_s* avatar);
Ptr<avatar::avatarLocator_s>* entityAvatarPinataBudGetLocator(avatar::avatarInst_s* avatar);
Ptr<avatar::avatarInst_s>* entityAvatarPinataBudGetOwner(avatar::avatarInst_s* avatar);
Ptr<bif::bifPartGroupBudInst_s>* entityAvatarPinataBudGetBud(avatar::avatarInst_s* avatar);
float* entityAvatarPinataBudGetBudData(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataBudGetPauseCount(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity
