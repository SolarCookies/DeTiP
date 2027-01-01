#pragma once

// entity_body_pinata_eyes, native: the functions of entity_body_pinata_eyes.cpp.

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

int32_t entityBodyPinataAvatarPointer_Serialise(serialise::serialiseStream_s* stream, Ptr<avatar::avatarInst_s>* element);
void entityBodyPinataEyesTick(entityBodyPinataInst_s* body, entityBodyPinataEyes_s* eyes);
void entityBodyPinataEyesSetMood(entityBodyPinataInst_s* body, entityBodyPinataEyes_s* eyes, int32_t mood);
int32_t entityBodyPinataEyes_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataEyes_s* eyes);

}  // namespace detip::native::entity
