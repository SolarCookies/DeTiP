// The garden's ground as ray queries see it (terrain_work.h, raytracing/ray_scene.h): the record that draws the ground
// colour hands over its field and height decode, from which the ray scene builds the ground's grid. The grass, the ice,
// the perimeter meshes and the water are not traced; the ground stands in for the grass. Its mods' surfaces go with it, for
// the light the glowing ones give (ground_emitters.h).

#include <cstring>

#include "render/raytracing/ray_scene.h"
#include "render/terrain/terrain_work.h"

namespace detip::native::render::terrain {

void TerrainWork::GatherRays(raytracing::RayGather& gather) const {
  // With the shadow passes' casters (RayGather::BeginCasters) the screen mask pass is asked too: its ground's shadow
  // fade, which the ray traced ground shadow takes as the game's does.
  if (gather.casters()) {
    for (const TerrainDraw& draw : draws) {
      if (draw.kind == DrawKind::kScreenMask) {
        gather.SetShadowFade(draw.constants.shadow_fade);
        return;
      }
    }
    return;
  }
  if (!fields) {
    return;
  }
  for (const TerrainDraw& draw : draws) {
    if (draw.kind == DrawKind::kGround) {
      raytracing::RayGround ground;
      ground.fields = fields;
      ground.surfaces = surfaces;
      std::memcpy(ground.height_decode, draw.constants.height_decode, sizeof(ground.height_decode));
      ground.width = width;
      gather.SetGround(ground);
      return;
    }
  }
}

}  // namespace detip::native::render::terrain
