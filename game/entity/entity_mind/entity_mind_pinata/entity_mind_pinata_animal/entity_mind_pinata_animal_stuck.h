#pragma once

// entity mind pinata animal stuck, native: an animal stuck behind other avatars: asking them to move, its contacts, its
// save.

#include <cstdint>

#include "game/entity/entity_mind_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::entity {

void _entityMindPinataAnimalStuckMessageHandler(entityMindPinataAnimalInst_s* mind, obj::objMsg_s* msg);
void entityMindPinataAnimalStuckTick(entityMindPinataAnimalInst_s* mind);
uint32_t entityMindPinataAnimalStuckSendMoveOutOfMyWay(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar, const ml::mlVec* position, float radius);
int32_t entityMindPinataAnimalStuckInst_Serialise(serialise::serialiseStream_s* stream, entityMindPinataAnimalStuckInst_s* stuck);

}  // namespace detip::native::entity
