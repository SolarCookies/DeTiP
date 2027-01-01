#pragma once

// entity_avatar_pinata_fertiliser, native: the fertiliser's functions, each marked with its guest symbol where it is
// defined (entity_avatar_pinata_fertiliser.cpp). A fertiliser is an avatar::avatarInst_s; its own part is
// FertiliserOf(avatar).
//
// Native only and unmarked: entityAvatarPinataFertiliserInstall, which puts the class's getter on the native object
// factory (obj::objDefSetClassFuncGet), as the guest's class table has it from the start.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

obj::objFunc_s* entityAvatarPinataFertiliserClassFuncGet();
uint32_t entityAvatarPinataFertiliser_meInstConstruct(avatar::avatarInst_s* inst);
void entityAvatarPinataFertiliser_meInstDestruct(avatar::avatarInst_s* inst);
void entityAvatarPinataFertiliser_meInstTick(avatar::avatarInst_s* inst);
void meFertiliserSetMode(avatar::avatarInst_s* inst, int32_t mode);
uint32_t entityAvatarPinataFertiliser_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);

void entityAvatarPinataFertiliserInstall();

}  // namespace detip::native::entity
