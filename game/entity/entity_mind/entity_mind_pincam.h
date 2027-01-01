#pragma once

// entity mind pincam, native: the pincam mind class (stage 1 game/entity/entity_mind/entity_mind_pincam.cpp and its
// goal steps): its table, messages and save. Each function is marked with its guest symbol where it is defined.
//
// The class plugs into the native obj module: entityMindPincamClassFuncGet fills its function table (the actor mind's
// with the pincam's slots over it) on its first call, and is handed to the class table for class 72.

#include <cstdint>

#include "game/entity/entity_pincam_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

void entityMindPincam_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityMindPincamClassFuncGet();
uint32_t entityMindPincam_meInstMessage(entityMindPincamInst_s* mind, obj::objMsg_s* msg);
void entityMindPincam_meHandleAvatarExchange(entityMindPincamInst_s* mind, avatar::avatarInst_s* from, avatar::avatarInst_s* to);
int32_t entityMindPincamInst_Serialise(serialise::serialiseStream_s* stream, entityMindPincamInst_s* mind);

}  // namespace detip::native::entity
