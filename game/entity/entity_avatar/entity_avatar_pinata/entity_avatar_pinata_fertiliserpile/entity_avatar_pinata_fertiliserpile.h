#pragma once

// entity_avatar_pinata_fertiliserpile, native: the fertiliser pile's functions by the source file they mirror, each
// marked with its guest symbol where it is defined. A pile is an avatar::avatarInst_s; its own part is
// FertiliserPileOf(avatar).
//
// Native only and unmarked: entityAvatarPinataFertiliserPileInstall, which puts the class's getter on the native
// object factory and its _Serialise on its node type.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_fertiliserpile.cpp
uint32_t entityAvatarPinataFertiliserPile_meInstConstruct(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataFertiliserPile_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
void entityAvatarPinataFertiliserPileSetMode(avatar::avatarInst_s* inst, int32_t mode, cursor::cursorInst_s* cursor);
void entityAvatarPinataFertiliserPile_meInstTick(avatar::avatarInst_s* inst);
int32_t entityAvatarPinataFertiliserPileInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);

// entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile_net.cpp
uint32_t _entityAvatarPinataFertiliserPileNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataFertiliserPileNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objFunc_s* entityAvatarPinataFertiliserPileClassFuncGet();
void _entityAvatarPinataFertiliserPileNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFertiliserPileNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFertiliserPileNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

void entityAvatarPinataFertiliserPileInstall();

}  // namespace detip::native::entity
