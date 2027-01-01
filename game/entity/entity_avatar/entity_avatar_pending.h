#pragma once

// entity_avatar, native: what the entity avatar classes share that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Each class folder has a
// pending header of its own for the rest of what it calls; a declaration two of them need lives here.
//
// Declarations other pending headers already have are repeated word for word (the pinata actor's pending headers
// declare pinataavatarAdjustOccupancyFromParams, _pinataavatarNetSyncCanSync and pinataavatarInstSetMature the same).

#include <cstdint>

#include "game/avatar/avatar.h"          // before avatar_pending.h, which uses its serialise declaration
#include "game/avatar/avatar_pending.h"  // platform::online: the net pack instances, the live sessions and messages
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::pinataavatar {

// The pinata avatar class (stage 1 game/pinataavatar/pinataavatar_class.cpp): pinataavatar_meGetSize(sizeInfo)
// (sub_82511DA0), pinataavatarClassFuncGet() (sub_82511DB8) and pinataavatarClassFuncInit(funcs) (sub_82511E18), the
// avatar's table with the pinata avatar's functions over it.
void pinataavatar_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* pinataavatarClassFuncGet();
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);

// _pinataavatarInstConstruct(avatar, params, isSerialising) (sub_82512DC0), _pinataavatarInstDestruct(avatar)
// (sub_82513138) and pinataavatarInst_Serialise(stream, avatar) (sub_82513618).
int32_t _pinataavatarInstConstruct(avatar::avatarInst_s* avatar, const obj::objParams_s* params, int32_t isSerialising);
void _pinataavatarInstDestruct(avatar::avatarInst_s* avatar);
int32_t pinataavatarInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* avatar);

// _pinataavatarMessageHandler(avatar, msg) (sub_82513A08), pinataavatarInstTick(avatar) (sub_82516080) and
// pinataavatarInstDraw(avatar, params) (sub_825131B0): the messages, tick and draw every entity class passes on to.
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

// The net sync sets the entity classes build on: the create (sub_82515318 pack, sub_825154B0 unpack, sub_82515278
// size, sub_82515310 params size, sub_825155E0 execute), the version 1 dynamic object create (sub_82512058,
// sub_82512218, sub_82511F70, sub_82512050, sub_82512390) and the version 2 one (sub_825125A0, sub_82512618,
// sub_82512530, sub_82512598, sub_82512680). The packers write at *offset and move it past what they wrote.
void _pinataavatarNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataavatarNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _pinataavatarNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _pinataavatarNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void _pinataavatarDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataavatarDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _pinataavatarDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t pinataavatarDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void _pinataavatarDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _pinataavatarDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _pinataavatarDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _pinataavatarDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// _pinataavatarNetSyncCanSync(inst) (sub_82515210): the pinata classes' should sync call, and
// pinataavatarAdjustOccupancyFromParams(avatar, visible) (sub_82513460): the juice's insert callback.
uint32_t _pinataavatarNetSyncCanSync(const obj::objInst_s* inst);
void pinataavatarAdjustOccupancyFromParams(avatar::avatarInst_s* avatar, uint32_t visible);

// pinataavatarInstSetMature(avatar, mature) (sub_825654D8): the avatar's maturity set and sent to the session.
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);

// pinataavatarSetYOffset(avatar) (sub_82513568) and pinataavatarSetXZ(avatar, pos, pyr) (sub_82513220).
void pinataavatarSetYOffset(avatar::avatarInst_s* avatar);
void pinataavatarSetXZ(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);

// The pinata avatar's impacts (stage 1 pinataavatar_impact.cpp): pinataavatarImpactDestroy(avatar) (sub_82512978),
// pinataavatarImpactPlayImpactSfx(avatar, a, user, cursor) (sub_82512B58) and pinataavatarImpactGetHitStrength(avatar,
// a) (sub_82512BF0, its answer read as a signed byte by some callers).
void pinataavatarImpactDestroy(avatar::avatarInst_s* avatar);
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor);
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);

// The pinata avatar's net messages: pinataavatarNetSyncSendHealthChange(avatar, healthy) (sub_82515E90) and
// pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar, canSell) (sub_82515C38).
void pinataavatarNetSyncSendHealthChange(avatar::avatarInst_s* avatar, uint32_t healthy);
void pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar::avatarInst_s* avatar, uint32_t canSell);

}  // namespace detip::native::pinataavatar

namespace detip::native::platform::online {

// The pinata pack workspace (0x83DBE370, netPackInst_s of 16 bytes each, built by the pinata net code): the pack
// instance at byte `offset` into it, as the original reads it inline (the bool pack most messages send a flag with is
// at +80, netPackGetFlagPack()).
netPackInst_s* netPackPinataGetPack(uint32_t offset);

}  // namespace detip::native::platform::online
