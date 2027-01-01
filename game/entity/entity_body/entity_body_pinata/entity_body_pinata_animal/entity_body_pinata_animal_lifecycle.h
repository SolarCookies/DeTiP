#pragma once

// entity body pinata animal lifecycle, native: an animal's life (the hours it has lived as an adult, its extra value,
// growing up, the actors it forgets) and the animal body's message handler (stage 1
// entity_body_pinata_animal_lifecycle.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// The lifecycle's modes (entityBodyPinataAnimalLifecycle_s.mode): 1 once the animal is a working adult, 3 old aged.
inline constexpr int32_t kLifecycleWorking = 1;
inline constexpr int32_t kLifecycleOldAged = 3;

uint32_t entityBodyPinataAnimalMessageHandler(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityBodyPinataAnimalLifecycleTick(entityBodyPinataAnimalInst_s* body, entityBodyPinataAnimalLifecycle_s* lifecycle);
int32_t entityBodyPinataAnimalLifecycle_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalLifecycle_s* lifecycle);
void entityBodyPinataAnimalForgetActor(entityBodyPinataAnimalInst_s* body, avatar::avatarInst_s* actor);

}  // namespace detip::native::entity
