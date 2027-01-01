#pragma once

// support_pinata_mateminigame, native: the fields of the mate mini game's settings asset the Loathers read: the
// settings record's Loather part (entitySceneControlPinataMateMiniGameLoatherSettings_s, the entity scene control's
// types header), which the misc loader fills from the asset's loose fields.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"

namespace detip::native::support {

using supportPinataMateMiniGameLoatherSettings_s = entity::scenecontrol::entitySceneControlPinataMateMiniGameLoatherSettings_s;

// The Loathers' part of a settings record.
inline const supportPinataMateMiniGameLoatherSettings_s* LoatherSettingsOf(const entity::scenecontrol::entitySceneControlPinataMateMiniGameSettings_s* settings) {
  return &settings->loather;
}

}  // namespace detip::native::support
