#pragma once

// entity body pinata animal tricks, native: an animal's tricks: learning them, the trick the player asks for, the
// alerts a trick fires and the cheer of the animals nearby (stage 1 entity_body_pinata_animal_tricks.cpp).

#include <cstdint>

#include "game/entity/entity_body_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// The tricks (entityBodyPinataAnimalTricks_s.currentTrick): the primary and the secondary.
inline constexpr int32_t kTrickPrimary = 1;
inline constexpr int32_t kTrickSecondary = 2;

uint32_t entityBodyPinataAnimalTricksRequestTrick(entityBodyPinataAnimalInst_s* body, int32_t trick);
void entityBodyPinataAnimalTricksSetLearningWindow(entityBodyPinataAnimalInst_s* body, uint32_t active);
int32_t entityBodyPinataAnimalTricks_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalTricks_s* tricks);
void entityBodyPinataAnimalTricks_meCheerNearbyAnimals(avatar::avatarInst_s* actor);
void entityBodyPinataAnimalTricksLearnTrick(entityBodyPinataAnimalInst_s* body, uint32_t learner, int32_t trick);

}  // namespace detip::native::entity
