// scene_light_apply, native: a scene's lighting made the one its frame is drawn with (0x82261DC8, converted from the
// IDB).

#include <algorithm>
#include <iterator>

#include "core/native.h"
#include "game/app/app_main_ida.h"
#include "game/draw/draw.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::scene {

// sceneApplyLightingParams(scene): the scene's ambient, sun, fog and point lights into the light module's workspace, and
// its depth of field into the post process settings.
void sceneApplyLightingParams(app::appScene_s* scene) {
  const sceneLightWorkspace_s& from = scene->light;
  light::lightMainWorkspace_s& to = *light::lightMainGetWorkspace();
  to.ambientCol = from.ambient.colour;
  to.modelAmbientCol = from.modelAmbient.colour;
  to.dirLightCol = from.directional.colour;
  to.dirLightDir = from.directional.dir;
  to.blueShiftScalar = from.blueShiftScalar;
  to.fogCol = from.fog.colour;
  to.fogOpacity = from.fog.opacity;
  to.fogNearDist = from.fog.nearDist;
  to.fogFarDist = from.fog.farDist;
  to.cubeFogEnabled = static_cast<int32_t>(from.enableCubeFog);
  to.pointLightList = from.pointLights;
  post::postSettings_s& settings = *post::postGetSettings();
  std::copy(std::begin(scene->dof.params), std::end(scene->dof.params), settings.dof);
}
DETIP_NATIVE(sub_82261DC8, sceneApplyLightingParams);

}  // namespace detip::native::scene
