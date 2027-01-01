// diggablesurface_plant, native: the plants standing on the surface: the plant count of the vertices under a plant,
// kept per vertex in plantField and sent to the other boxes.

#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "core/native.h"

namespace detip::native::diggablesurface {

using namespace constant;

// diggablesurfacePlantUpdateAtWp(surface, wp, radius, add): a plant added (add set) or removed at wp: every vertex of
// the box of (wp -+ radius) (its last row and column left out) within radius of wp counts one plant more or one less in
// plantField (never below 0), the count of vertices with plants follows, and each such vertex is sent to the other
// boxes. Then the A* nodes over the box (at wp's height) are updated.
void diggablesurfacePlantUpdateAtWp(diggablesurfaceInst_s* surface, const mlVec* wp, float radius, uint32_t add) {
  const float lowX = wp->x - radius;
  const float lowZ = wp->z - radius;
  const float highX = wp->x + radius;
  const float highZ = wp->z + radius;
  const mlVec min{lowX, wp->y, lowZ};
  const mlVec max{highX, wp->y, highZ};
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(lowX), Int(lowZ), &x0, &z0);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(highX), Int(highZ), &x1, &z1);
  const float radiusSquared = radius * radius;
  for (int32_t z = z0; z < z1; ++z) {
    const float zAlong = static_cast<float>(z) * kPerVertex;
    for (int32_t x = x0; x < x1; ++x) {
      const float width = surface->width;
      const float halfWidth = width * 0.5f;
      const float worldX = static_cast<float>(x) * kPerVertex * width - halfWidth;
      const float worldZ = zAlong * width - halfWidth;
      const float dx = wp->x - worldX;
      const float dz = wp->z - worldZ;
      if (dx * dx + dz * dz > radiusSquared) {
        continue;
      }
      uint32_t& plants = surface->field.plantField[Vertex(x, z)];
      if (add != 0) {
        if (plants == 0) {
          ++surface->numVerticesPlant;
        }
        ++plants;
      } else if (plants >= 1) {
        --plants;
        if (plants == 0) {
          --surface->numVerticesPlant;
        }
      }
      diggablesurfaceNetSendPlantFieldUpdate(x, z, plants);
    }
  }
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, 0, 1);
}
DETIP_NATIVE(sub_823044E0, diggablesurfacePlantUpdateAtWp);

}  // namespace detip::native::diggablesurface
