#pragma once

// entity_scenecontrol_pinata_competitionlobby2, native: the pinata competition lobby scene controller's functions (each
// marked with its guest symbol where it is defined). The class's own steps are file local.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionlobby2_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataCompetitionLobby2ClassFuncGet();

// The lobby's getter handed to the class table (native only, unmarked). The lobby has no serialiser of its own.
void entitySceneControlPinataCompetitionLobby2Install();

}  // namespace detip::native::entity::scenecontrol
