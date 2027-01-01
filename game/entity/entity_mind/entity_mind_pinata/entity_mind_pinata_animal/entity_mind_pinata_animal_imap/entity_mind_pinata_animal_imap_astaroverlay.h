#pragma once

// entity mind pinata animal imap astar overlay, native: the animal mind's A* overlay: extra path costs from the cells
// of its influence map about a threshold.

#include "game/entity/entity_mind_types.h"

namespace detip::native::entity {

void entityMindPinataAnimalIMapAStarOverlayCalculate(entityMindPinataAnimalIMapAStarOverlay_s* overlay);
void entityMindPinataAnimalIMapAStarOverlay_meCleanMapAndDependents(entityMindPinataAnimalIMapAStarOverlay_s* overlay);

}  // namespace detip::native::entity
