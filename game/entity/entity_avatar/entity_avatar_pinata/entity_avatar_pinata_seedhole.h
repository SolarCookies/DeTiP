#pragma once

// entity_avatar_pinata_seedhole, native: the seed hole's functions, each marked with its guest symbol where it is
// defined (entity_avatar_pinata_seedhole.cpp). A hole is an avatar::avatarInst_s; its own part is SeedHoleOf(avatar).
//
// Native only and unmarked: entityAvatarPinataSeedHoleInstall, which puts the class's getter on the native object
// factory and its _Serialise on its node type.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityAvatarPinataSeedHole_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataSeedHoleClassFuncGet();
uint32_t entityAvatarPinataSeedHole_meInstConstruct(avatar::avatarInst_s* hole);
void entityAvatarPinataSeedHole_meInstDestruct(avatar::avatarInst_s* hole);
void entityAvatarPinataSeedHole_meInstTick(avatar::avatarInst_s* hole);
void entityAvatarPinataSeedHole_meSetMode(avatar::avatarInst_s* hole, int32_t mode);
uint32_t entityAvatarPinataSeedHole_meInstMessage(avatar::avatarInst_s* hole, obj::objMsg_s* msg);
int32_t entityAvatarPinataSeedHoleInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* hole);
void entityAvatarPinataSeedHoleSetShopSeed(avatar::avatarInst_s* hole, avatar::avatarInst_s* seed);
void entityAvatarPinataSeedHoleNetSyncSendFill(avatar::avatarInst_s* hole);

void entityAvatarPinataSeedHoleInstall();

}  // namespace detip::native::entity
