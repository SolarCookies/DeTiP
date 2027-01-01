#pragma once

// entity body pinata animal special ability, native: an animal's special ability, its colour displacement modes and
// the producers among them (stage 1 entity_body_pinata_animal_specialability.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// The colour displacement modes (entityBodyPinataAnimalSpecialAbility_s.displacementMode).
inline constexpr int32_t kDisplacementPulse = 1;    // fully on, pulsing
inline constexpr int32_t kDisplacementOff = 2;
inline constexpr int32_t kDisplacementFadeIn = 3;
inline constexpr int32_t kDisplacementFadeOut = 4;

void entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(entityBodyPinataAnimalSpecialAbility_s* ability, int32_t mode);
int32_t entityBodyPinataAnimalSpecialAbility_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalSpecialAbility_s* specialAbility);
void entityBodyPinataAnimalSpecialAbilityPreAnimUpdate(entityBodyPinataAnimalInst_s* body);
void entityBodyPinataAnimalSpecialAbilityMessage(entityBodyPinataAnimalInst_s* body, obj::objMsg_s* msg);

}  // namespace detip::native::entity
