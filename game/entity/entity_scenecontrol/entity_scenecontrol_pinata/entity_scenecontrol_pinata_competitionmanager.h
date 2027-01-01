#pragma once

// entity_scenecontrol_pinata_competitionmanager, native: the pinata competition manager scene controller's functions
// other files call (each marked with its guest symbol where it is defined), and the race's track item made here in
// stage 1's file. The class's own steps are file local.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionmanager_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataCompetitionManagerClassFuncGet();

// competitionRace2TrackItemCreate(item, scale, pos, lane, distance) (name proposed): a race track item spawned.
void competitionRace2TrackItemCreate(competitionRace2TrackItem_s* item, float scale, const ml::mlVec* pos, uint32_t lane, uint32_t distance);

// The manager's getter handed to the class table (native only, unmarked). The manager has no serialiser of its own.
void entitySceneControlPinataCompetitionManagerInstall();

}  // namespace detip::native::entity::scenecontrol
