#pragma once

// entity_avatar_pinata_spadepart, native: the spade's parts (head, handle, extra) as avatars of their own, and the part
// units the spade holds them in. Each function is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_spadepart.cpp
obj::objFunc_s* entityAvatarPinataSpadePartClassFuncGet();
uint32_t entityAvatarPinataSpadePart_meInstConstruct(avatar::avatarInst_s* part, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataSpadePart_meInstDestruct(avatar::avatarInst_s* part);
void entityAvatarPinataSpadePart_meInstTick(avatar::avatarInst_s* part);
void entityAvatarPinataSpadePart_meSetSpadePartMode(avatar::avatarInst_s* part, int32_t mode);
int32_t entityAvatarPinataSpadePartInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* part);

// The part's instance and parameter sizes (native only, unmarked: the guest's table points at the store's getSize,
// sub_8236E7F0, which reports 3800 and 616 for both classes).
void entityAvatarPinataSpadePart_meGetSize(obj::objSizeInfo_s* sizeInfo);

// entity_avatar_pinata_spadepart_unit.cpp
void entityAvatarPinataSpadePartUnitKill(entityAvatarPinataSpadePartUnit_s* unit);
void entityAvatarPinataSpadePartUnitSetPart(entityAvatarPinataSpadePartUnit_s* unit, avatar::avatarInst_s* spade, int32_t tag);
int32_t entityAvatarPinataSpadePartUnit_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataSpadePartUnit_s* unit);

}  // namespace detip::native::entity
