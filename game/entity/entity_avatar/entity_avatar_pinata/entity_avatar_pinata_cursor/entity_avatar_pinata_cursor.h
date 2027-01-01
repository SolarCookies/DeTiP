#pragma once

// entity_avatar_pinata_cursor, native: the cursor avatar's functions with native versions, by the source file they
// mirror. Each is marked with its guest symbol where it is defined. A cursor avatar is an avatar::avatarInst_s; its own
// part is CursorAvatarOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorCookieCutterAppearance_s;  // a garden cursor's wedge appearance (its colours first)

}  // namespace detip::native::cursor

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_cursor.cpp
void entityAvatarPinataCursor_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataCursorClassFuncGet();
uint32_t entityAvatarPinataCursor_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataCursor_meInstDestruct(avatar::avatarInst_s* inst);
void entityAvatarPinataCursorProjectedTextureInit(avatar::avatarInst_s* inst, cursor::cursorInst_s* player);
void entityAvatarPinataCursor_meStartFx(avatar::avatarInst_s* cursor);
void entityAvatarPinataCursor_meStopFx(avatar::avatarInst_s* cursor);
void entityAvatarPinataCursor_meGetTargetWaistSize(avatar::avatarInst_s* inst, uint32_t set);
uint32_t entityAvatarPinataCursorSetTarget(avatar::avatarInst_s* token, avatar::avatarInst_s* target, uint32_t a, uint32_t b);
void entityAvatarPinataCursor_meSetXZOfPickingUp(avatar::avatarInst_s* inst);
void entityAvatarPinataCursor_meSetXZFromPickedUp(avatar::avatarInst_s* inst, const ml::mlVec* pos);
void entityAvatarPinataCursor_meSetXZ(avatar::avatarInst_s* inst, const ml::mlVec* pos, const ml::mlRot_s* pyr);
void entityAvatarPinataCursor_meInstTick(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCursor_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
int32_t entityAvatarPinataCursorWedge_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataCursorWedge_s* wedge);
int32_t entityAvatarPinataCursorInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
void entityAvatarPinataCursorInstall();  // native only: the getter put on the native object factory

// entity_avatar_pinata_cursor_ring.cpp
void entityAvatarPinataCursor_meTickFx(avatar::avatarInst_s* inst, float step);
void entityAvatarPinataCursor_meTickSize(avatar::avatarInst_s* inst);
void entityAvatarPinataCursor_meTickWedges(avatar::avatarInst_s* inst, float step);
void entityAvatarPinataCursorCalcBumpiness(avatar::avatarInst_s* inst);
void entityAvatarPinataCursorSetWedgeColour(avatar::avatarInst_s* inst, uint32_t colour, int32_t immediate);
void entityAvatarPinataCursorSetWedgeColours(avatar::avatarInst_s* wedge, const cursor::cursorCookieCutterAppearance_s* appearance, uint32_t carrying);
int32_t entityAvatarPinataCursor_meInstDraw(avatar::avatarInst_s* inst, const scene::sceneObjDrawParams_s* params);
void entityAvatarPinataCursor_meCursorThreadStateCapture(const avatar::avatarInst_s* inst, avatar::avatarThreadState_s* state);
int32_t entityAvatarPinataCursor_meCursorThreadStateSize();
cursor::cursorInst_s* entityAvatarPinataGetHolderCursor(const avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity
