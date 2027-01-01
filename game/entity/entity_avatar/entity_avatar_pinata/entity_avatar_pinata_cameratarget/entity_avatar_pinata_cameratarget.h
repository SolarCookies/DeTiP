#pragma once

// entity_avatar_pinata_cameratarget, native: the camera target's functions with native versions. Each is marked with
// its guest symbol where it is defined. A camera target is an avatar::avatarInst_s; its own part is
// CameraTargetOf(avatar). The competitor stage 1 keeps in the same file is in entity_avatar_pinata_competitor.h.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_cameratarget.cpp
void entityAvatarPinataCameraTarget_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataCameraTargetClassFuncGet();
uint32_t entityAvatarPinataCameraTarget_meInstConstruct(avatar::avatarInst_s* inst);
void entityAvatarPinataCameraTarget_meInstTick(avatar::avatarInst_s* inst);
int32_t entityAvatarPinataCameraTargetInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
void entityAvatarPinataCameraTargetInstall();  // native only: the getter put on the native object factory

}  // namespace detip::native::entity
