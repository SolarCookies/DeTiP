#pragma once

// entity mind pinata animal imap, native: the animal mind's influence map: its creation, the sight test its update
// policy uses and the food and friend or foe influences it weighs.

#include <cstdint>

#include "game/entity/entity_mind_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

void entityMindPinataAnimalIMapOnSceneInsert(entityMindPinataAnimalInst_s* mind);
int32_t entityMindPinataAnimalIMapCellFormatIsInVisibleRange(avatar::avatarInst_s* avatar, const ml::mlVec* position, float adjustment);
int32_t entityMindPinataAnimalIMapEvaluateInfluence_Food(avatar::avatarInst_s* avatar, avatar::avatarInst_s* candidate, float* value);
int32_t entityMindPinataAnimalIMapEvaluateInfluence_FriendFoe(avatar::avatarInst_s* avatar, avatar::avatarInst_s* candidate, float* value);

}  // namespace detip::native::entity
