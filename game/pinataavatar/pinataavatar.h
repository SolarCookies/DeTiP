#pragma once

// pinataavatar, native (stage 2): the pinata avatar class (stage 1 game/pinataavatar, its net sync files aside): the
// class table, construction, drawing, saving, the impacts, the messages, the insertion into a scene and the tick.
//
// The instance and parameter layouts are in game/entity/entity_avatar/entity_avatar_types_pending.h, where the entity
// classes built on the pinata avatar found them first; game/entity/entity_avatar/entity_avatar_pending.h declares the
// functions those classes call with the same signatures as here.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::ds {

struct dsHandleUnit_s;

}  // namespace detip::native::ds

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::scene {

struct sceneObjDrawParams_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::pinataavatar {

// pinataavatar_class.cpp
void pinataavatar_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* pinataavatarClassFuncGet();
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);

// pinataavatar_impact.cpp
void pinataavatarImpactHandleImpact(avatar::avatarInst_s* avatar, pinataavatarImpact_s* impact, int32_t kind, int32_t user, cursor::cursorInst_s* cursor);
void pinataavatarImpactDestroy(avatar::avatarInst_s* avatar);
int32_t pinataavatarImpact_Serialise(serialise::serialiseStream_s* stream, pinataavatarImpact_s* impact);
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor);
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);
void pinataavatarImpactSetHitPointsFromLive(avatar::avatarInst_s* avatar, uint32_t source, float hitPoints);

// pinataavatar_inst.cpp
int32_t _pinataavatarInstConstruct(avatar::avatarInst_s* avatar, const obj::objParams_s* params, int32_t isSerialising);
int32_t pinataavatarInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* avatar);
void _pinataavatarInstDestruct(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
void pinataavatarAdjustOccupancyFromParams(avatar::avatarInst_s* avatar, uint32_t visible);
void pinataavatarSetYOffset(avatar::avatarInst_s* avatar);
void pinataAvatarAdjustOccupancy(avatar::avatarInst_s* avatar, uint32_t on, uint32_t occupancy);
void pinataavatarSetupVertexPath(avatar::avatarInst_s* avatar);
uint32_t mePlaceHere(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
void pinataavatarSetXZ(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);  // native only
ds::dsHandleUnit_s* pinataavatarGetTargetGroup(const avatar::avatarInst_s* avatar);     // native only
Ptr<ds::dsHandleUnit_s> pinataavatarGetTargetGroup(avatar::avatarInst_s* home);          // native only

// pinataavatar_message.cpp
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstRunInsertionStuff(avatar::avatarInst_s* avatar);
void pinataavatar_meMoldGeometryApply(avatar::avatarInst_s* avatar, int32_t apply);
void pinataavatar_meAnimSync(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);

// pinataavatar_tick.cpp
uint32_t pinataavatarHandleOwnerChangeMessage(void* unused, const live::liveMsg_s* msg, uint32_t offset);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar
