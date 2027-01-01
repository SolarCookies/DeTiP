#pragma once

// garden, native: what the garden's perimeter, perimeter box, regions, way points and A* code call that garden_pending.h
// does not declare. Declared only, with the guest symbol each stands for; each is word for word the declaration its
// own module or another pending header already has.

#include <cstdint>

#include "game/garden/garden_pending.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataWeatherController_meSendLightLevels(first, second, flag) (sub_824130C0): the weather's light
// levels sent to every connected box. Native, in entity_scenecontrol_pinata_weathercontroller.h, whose types header
// clashes with the garden's pending header (as garden_pending.h notes for meSetWeatherField); repeated here word for
// word.
void entitySceneControlPinataWeatherController_meSendLightLevels(float first, float second, uint32_t flag);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in actor_body_pending.h and asset_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl
