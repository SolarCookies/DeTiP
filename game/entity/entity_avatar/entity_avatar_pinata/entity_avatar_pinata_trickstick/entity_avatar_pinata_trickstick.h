#pragma once

// entity_avatar_pinata_trickstick, native: the trick stick's functions with native versions. Each is marked with its
// guest symbol where it is defined. A stick is an avatar::avatarInst_s; its own part is TrickStickOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

// entity_avatar_pinata_trickstick.cpp
obj::objFunc_s* entityAvatarPinataTrickStickClassFuncGet();
void entityAvatarPinataTrickStick_meGetSize(obj::objSizeInfo_s* sizeInfo);  // native only: the guest's table shares the camera target's
uint32_t entityAvatarPinataTrickStick_meInstConstruct(avatar::avatarInst_s* stick);
void entityAvatarPinataTrickStick_meInstTick(avatar::avatarInst_s* stick);
uint32_t entityAvatarPinataTrickStick_meInstMessage(avatar::avatarInst_s* stick, obj::objMsg_s* msg);
uint32_t meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(avatar::avatarInst_s* stick);
void entityAvatarPinataTrickStickInstall();  // native only: the getter put on the native object factory

}  // namespace detip::native::entity
