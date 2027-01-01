// diggablesurface_hits, native: how things stand on and collide with the garden ground: the height under a point and
// under a sphere, a point's and a sphere's path and a sphere's triangles against the ground and the water, the hit
// meshes kept up after an edit, and the grass cleared along a box.
//
// The hit meshes are built by diggableSurfaceBuildFinBuffers and kept up by the brushes. Full resolution: 129 by 129
// hit vertices (vertex z * 129 + x): x and z the vertex's world position, y its height clamped to [-31, 41]; 128 by 128
// quads (quad x * 128 + z), two triangles each. Half resolution: 65 by 65 vertices (vertex hz * 65 + hx), each the full
// resolution vertex (2 hx, 2 hz) with its y raised towards the highest of the four full resolution vertices around it;
// 64 by 64 quads (quad hx * 64 + hz) split the same way.
//
// The moving tests run vector code in the original.

#include <algorithm>
#include <bit>

#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/ds/ds_list.h"
#include "lib/intersect/intersect.h"
#include "ml/ml_isect.h"
#include "ml/ml_sphere_sweep.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_vec_b3.h"
#include "core/native.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

constexpr float kNoHeight = -1000.0f;                                              // 0x8210AA08
constexpr float kWaterPlane = -3.0f;                                               // 0x821611BC
constexpr float kHalfResolutionRaise = std::bit_cast<float>(0x3F4CCCCDu);          // 0.8, 0x8204CCD0
constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);    // 0x821611A0
constexpr float kParallel = std::bit_cast<float>(0x3456BF95u);  // 2e-7, 0x82161288: the least determinant a triangle may have
constexpr float kLastQuad = 127.0f;                                                // 0x82161738
constexpr float kThird = std::bit_cast<float>(0x3EAAAAABu);                        // 0x821612D0
constexpr mlVec kUp{0.0f, 1.0f, 0.0f};                                           // 0x820EB784

// SurfaceMask_e bits the ground's hits carry.
constexpr uint32_t kSurfaceMaskGround = 12;      // SurfaceMask_Solid | SurfaceMask_Floor
constexpr uint32_t kSurfaceMaskWater = 0x10000;  // SurfaceMask_Water

constexpr uint8_t kPrimTriSize = 40;

// A quad coordinate kept within [0, 127] the way the original does it, through floats and fsel.
int32_t ClampQuad(int32_t value) {
  return Int(std::min(std::max(0.0f, static_cast<float>(value)), kLastQuad));
}

// The triangle of a hit triangle as the primitive of a hit.
void SetPrimitiveTriangle(hit::HitResult_s* hit, const mlVec& a, const mlVec& b, const mlVec& c) {
  prim::PrimTri_s& tri = hit->primitive.tri;
  tri.head.size = kPrimTriSize;
  tri.head.type = prim::kPrimTypeTri;
  tri.head.valid = 1;
  tri.corner[0] = a;
  tri.corner[1] = b;
  tri.corner[2] = c;
  tri.head.size = kPrimTriSize;
}

// The fields every ground and water hit sets the same way.
void SetHitFields(hit::HitResult_s* hit, uint32_t surfaceMask) {
  hit->surfaceFlags = 0;
  hit->partId = -1;
  hit->label = 0;
  hit->surfaceType = 0;
  hit->surfaceMask = surfaceMask;
  hit->ref = nullptr;
  hit->isValid = 1;
}

}  // namespace

// diggablesurfaceClearGrassInBox(surface, x0, x1, z0, z1, finVertices) (name proposed): the grass and long grass of
// every vertex in the box cut to 0 (the grass vertex counts kept), the locked fin vertex buffer's long grass byte
// cleared and its dried byte rewritten, then the A* graph, the attribute texture's dirty rectangle and the changed
// vertex box grown over it and the change sent to the scene. The box is inclusive; note the argument order.
void diggablesurfaceClearGrassInBox(diggablesurfaceInst_s* surface, int32_t x0, int32_t x1, int32_t z0, int32_t z1, diggablesurfaceFinVertex_s* finVertices) {
  diggableSurfaceField_s& field = surface->field;
  for (int32_t z = z0; z <= z1; ++z) {
    for (int32_t x = x0; x <= x1; ++x) {
      const uint32_t vertex = Vertex(x, z);
      float& grass = field.grassLengthField[vertex];
      float& longGrass = field.longGrassLengthField[vertex];
      diggablesurfaceFinVertex_s* fin = FinVertex(finVertices, x, z);
      if (grass > 0.0f) {
        if (field.driedGroundField[vertex] > 0.0f) {
          --surface->numVerticesWithDriedGrass;
        }
        grass = 0.0f;
        --surface->numVerticesWithGrass;
      }
      if (longGrass > 0.0f) {
        longGrass = 0.0f;
        if (fin != nullptr) {
          fin->longGrass = 0;
        }
      }
      if (fin != nullptr) {
        fin->dried = FieldByte(field.driedGroundField[vertex]);
      }
    }
  }
  const float spacing = surface->width;
  const float lowY = ClampHeight(field.heightField[Vertex(x0, z0)]);
  const float highY = ClampHeight(field.heightField[Vertex(x1, z1)]);
  const float halfSpacing = spacing * 0.5f;
  const mlVec min{VertexToWorld(x0, spacing, halfSpacing), lowY, VertexToWorld(z0, spacing, halfSpacing)};
  const mlVec max{VertexToWorld(x1, spacing, halfSpacing), highY, VertexToWorld(z1, spacing, halfSpacing)};
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, 0, 1);
  diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(surface, x0, z0, x1, z1);
  diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1);
  support::supportPinataMsg_Send_DiggableSurface_Modified(SceneOf(surface), x0, z0, x1, z1);
}
DETIP_NATIVE(sub_822F74D0, diggablesurfaceClearGrassInBox);

// diggablesurfaceHitsDoVerticalBarycentricHitTest(surface, pos, heightOut): the height of the full resolution hit mesh
// straight under (or over) pos, by the barycentric weights of the triangle pos falls in. 0 when pos is off the surface.
// The quad comes from the clamped quad coordinates, the triangle from the rounded grid position's fractions.
int32_t diggablesurfaceHitsDoVerticalBarycentricHitTest(const diggablesurfaceInst_s* surface, const mlVec* pos, float* heightOut) {
  if (diggablesurfaceInstGetPositionIsWithin(surface, pos) == 0) {
    return 0;
  }
  int32_t quadX;
  int32_t quadZ;
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, pos, &quadX, &quadZ);
  const float px = pos->x;
  const float pz = pos->z;
  const float perUnit = 1.0f / surface->width;
  const float gridX = (px * perUnit + 0.5f) * kVerticesAcross;
  const float gridZ = (pz * perUnit + 0.5f) * kVerticesAcross;
  const float wholeX = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(gridX) - kJustUnderHalf));
  const float wholeZ = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(gridZ) - kJustUnderHalf));
  const float fractionX = gridX - wholeX;
  const float fractionZ = gridZ - wholeZ;
  const uint32_t triangle = fractionZ > fractionX ? 1u : 0u;

  const uint32_t quad = static_cast<uint32_t>(quadX) * static_cast<uint32_t>(kQuads) + static_cast<uint32_t>(quadZ);
  const diggablesurfaceHitTriangle_s& corners = surface->hitGridIndices[quad][triangle];
  const mlVec& a = surface->hitGridVertices[corners.corner[0]];
  const mlVec& b = surface->hitGridVertices[corners.corner[1]];
  const mlVec& c = surface->hitGridVertices[corners.corner[2]];
  const float areaInverse = surface->baryRecipDenomLambda1[triangle];
  const float areaInverseNeg = surface->baryRecipDenomLambda2[triangle];

  const float toCx = c.x - px;
  const float toCz = c.z - pz;
  const float weightA = ((b.x - c.x) * toCz - (b.z - c.z) * toCx) * areaInverse;
  const float weightB = ((a.x - c.x) * toCz - (a.z - c.z) * toCx) * areaInverseNeg;
  const float weightC = (1.0f - weightA) - weightB;
  *heightOut = a.y * weightA + weightC * c.y + b.y * weightB;
  return 1;
}
DETIP_NATIVE(sub_822F7768, diggablesurfaceHitsDoVerticalBarycentricHitTest);

// diggablesurfaceHitsTestVerticalSphereForAnimalHitsResolver(surface, from, to, radius, ignorePaving, heightOut): the
// height a sphere of radius resting on the ground at from would sit at: the highest of the hit mesh under the four
// corners of its square and of every heightField vertex inside it (from -1000 up), plus the paving factor at to (unless
// ignorePaving) or, in a sub garden, the trap height at to, plus the radius; written to heightOut. 0 when neither of
// two opposite corners is on the surface, 1 when the height is outside the span of from.y and to.y, 2 when within it.
uint32_t diggablesurfaceHitsTestVerticalSphereForAnimalHitsResolver(const diggablesurfaceInst_s* surface, const mlVec* from, const mlVec* to, float radius, uint32_t ignorePaving, float* heightOut) {
  const float lowX = from->x - radius;
  const float lowZ = from->z - radius;
  const float highX = from->x + radius;
  const float highZ = from->z + radius;
  const mlVec lowCorner{lowX, from->y, lowZ};
  const mlVec highCorner{highX, from->y, highZ};
  const mlVec acrossCorner{highX, from->y, lowZ};
  const mlVec alongCorner{lowX, from->y, highZ};
  if (diggablesurfaceInstGetPositionIsWithin(surface, &lowCorner) == 0 && diggablesurfaceInstGetPositionIsWithin(surface, &highCorner) == 0) {
    return 0;
  }

  const int32_t vertexLowX = Int(lowX);
  const int32_t vertexLowZ = Int(lowZ);
  float top = kNoHeight;
  int32_t firstVertexX;
  int32_t firstVertexZ;
  int32_t lastVertexX;
  int32_t lastVertexZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, vertexLowX, vertexLowZ, &firstVertexX, &firstVertexZ);
  const int32_t vertexHighZ = Int(highZ);
  const int32_t vertexHighX = Int(highX);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, vertexHighX, vertexHighZ, &lastVertexX, &lastVertexZ);

  for (const mlVec* corner : {&lowCorner, &highCorner, &acrossCorner, &alongCorner}) {
    float cornerHeight;
    if (diggablesurfaceHitsDoVerticalBarycentricHitTest(surface, corner, &cornerHeight) != 0) {
      top = std::max(cornerHeight, top);
    }
  }

  for (int32_t vx = firstVertexX + 1; vx <= lastVertexX; ++vx) {
    for (int32_t vz = firstVertexZ + 1; vz <= lastVertexZ; ++vz) {
      top = std::max(surface->field.heightField[Vertex(vx, vz)], top);
    }
  }

  garden::gardenMain_s* garden = surface->garden;
  app::appScene_s* scene = garden::gardenMainGetScene(garden);
  if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    const float trap = traps::trapsManagerIsTrapHere(app::appSceneGetId(scene), to);
    top += trap;
  } else if (ignorePaving == 0) {
    const float paving = garden::gardenPavingGetPavingFactorAtPos(garden, to);
    top += paving;
  }

  const float toY = to->y;
  const float height = top + radius;
  const float fromY = from->y;
  *heightOut = height;
  if (height < std::min(fromY, toY)) {
    return 1;
  }
  return height > std::max(toY, fromY) ? 1u : 2u;
}
DETIP_NATIVE(sub_822F7960, diggablesurfaceHitsTestVerticalSphereForAnimalHitsResolver);

// diggablesurfaceHitsTestMovingPoint(surface, from, to, mask, ignoreMask, hit): the first point of the segment from
// from to to on the half resolution hit mesh (each triangle tested from its upper side only, over the quads of the
// segment's box grown by 2 quads), or with water in mask and not in ignoreMask on the water plane (y -3), whichever
// comes first. On a hit, hit holds the point, the normal (the triangle's, or up for water), the triangle as the
// primitive and the ground or water mask; returns 1. 0 and hit untouched on a miss.
int32_t diggablesurfaceHitsTestMovingPoint(const diggablesurfaceInst_s* surface, const mlVec* from, const mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* hit) {
  const mlVec delta = *to - *from;
  int32_t fromX;
  int32_t fromZ;
  int32_t toX;
  int32_t toZ;
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, from, &fromX, &fromZ);
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, to, &toX, &toZ);
  const int32_t minX = std::min(toX, fromX);
  const int32_t minZ = std::min(toZ, fromZ);
  const int32_t maxX = std::max(fromX, toX);
  const int32_t maxZ = std::max(fromZ, toZ);
  const int32_t firstZ = ClampQuad(minZ - 2);
  const int32_t lastZ = ClampQuad(maxZ + 2);
  const int32_t firstX = ClampQuad(minX - 2);
  const int32_t lastX = ClampQuad(maxX + 2);

  bool found = false;
  bool onWater = false;
  float nearest = 1.0f;
  uint32_t cornerA = 0;
  uint32_t cornerB = 0;
  uint32_t cornerC = 0;
  for (int32_t quadZ = firstZ; quadZ <= lastZ; quadZ += 2) {
    const int32_t halfZ = quadZ / 2;
    for (int32_t quadX = firstX; quadX <= lastX; quadX += 2) {
      const uint32_t quad = static_cast<uint32_t>(quadX / 2) * static_cast<uint32_t>(kHalfQuads) + static_cast<uint32_t>(halfZ);
      for (const diggablesurfaceHitTriangle_s& corners : surface->hitGridIndicesHalfResolution[quad]) {
        const mlVec& a = surface->hitGridVerticesHalfResolution[corners.corner[0]];
        const mlVec& b = surface->hitGridVerticesHalfResolution[corners.corner[1]];
        const mlVec& c = surface->hitGridVerticesHalfResolution[corners.corner[2]];

        // Moller and Trumbore, culling triangles seen from below, in the original's three vector steps.
        const mlVec edgeAC = c - a;
        const mlVec edgeAB = b - a;
        const mlVec p = Cross(delta, edgeAC);
        const float determinant = Dot(edgeAB, p);
        if (determinant < kParallel) {
          continue;
        }
        const mlVec offset = *from - a;
        const float u = Dot(offset, p);
        const mlVec q = Cross(offset, edgeAB);
        const float along = Dot(edgeAC, q);
        const float v = Dot(delta, q);
        const float t = along / determinant;
        if (u < 0.0f || v < 0.0f || v + u > determinant || t < 0.0f || t > 1.0f) {
          continue;
        }
        if (found && !(t < nearest)) {
          continue;
        }
        found = true;
        cornerC = corners.corner[2];
        onWater = false;
        cornerB = corners.corner[1];
        nearest = t;
        cornerA = corners.corner[0];
      }
    }
  }

  if (((mask & ~ignoreMask) & kSurfaceMaskWater) != 0) {
    const mlVec plane{0.0f, 1.0f, 0.0f};
    float t;
    if (ml::mlRayHitPlane(&plane, kWaterPlane, from, &delta, &t)) {
      if (!found || t < nearest) {
        found = true;
        nearest = t;
        onWater = true;
      }
    }
  }
  if (!found) {
    return 0;
  }

  const mlVec scaledAlong = delta * nearest;
  hit->point = scaledAlong;
  mlVec normal{0.0f, 1.0f, 0.0f};
  hit->point.x = scaledAlong.x + from->x;  // from may be hit->point: read after the store, as the original
  hit->point.y = scaledAlong.y + from->y;
  hit->point.z = scaledAlong.z + from->z;
  if (!onWater) {
    const mlVec& a = surface->hitGridVerticesHalfResolution[cornerA];
    const mlVec& b = surface->hitGridVerticesHalfResolution[cornerB];
    const mlVec& c = surface->hitGridVerticesHalfResolution[cornerC];
    const mlVec ab = b - a;
    const mlVec ac = c - a;
    SetPrimitiveTriangle(hit, a, b, c);
    // The normal (C - A) x (B - A), up for the triangles the test accepts.
    normal = Cross(ab, ac);
  }
  ml::mlVecNormalizeOr(&hit->normal, &normal, &kUp);
  SetHitFields(hit, onWater ? kSurfaceMaskWater : kSurfaceMaskGround);
  return 1;
}
DETIP_NATIVE(sub_822F7C40, diggablesurfaceHitsTestMovingPoint);

// diggablesurfaceHitsTestStaticSphere(surface, origin, radius, mask, ignoreMask, hitList): every full resolution hit
// triangle the sphere touches (over the quads of its box) added to the list as a ground hit (point the sphere's centre,
// normal 0, the triangle as the primitive), and with water in mask and not in ignoreMask, a water hit when the sphere
// reaches down to the water plane (y -3). hitList may be null, to ask only. 1 when anything was hit.
int32_t diggablesurfaceHitsTestStaticSphere(const diggablesurfaceInst_s* surface, const mlVec* origin, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* hitList) {
  const mlVec low{origin->x - radius, origin->y - radius, origin->z - radius};
  const mlVec high{origin->x + radius, origin->y + radius, origin->z + radius};
  int32_t firstX;
  int32_t firstZ;
  int32_t lastX;
  int32_t lastZ;
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, &low, &firstX, &firstZ);
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, &high, &lastX, &lastZ);

  int32_t hit = 0;
  for (int32_t quadZ = firstZ; quadZ <= lastZ; ++quadZ) {
    for (int32_t quadX = firstX; quadX <= lastX; ++quadX) {
      const uint32_t quad = static_cast<uint32_t>(quadX) * static_cast<uint32_t>(kQuads) + static_cast<uint32_t>(quadZ);
      for (const diggablesurfaceHitTriangle_s& corners : surface->hitGridIndices[quad]) {
        const mlVec& a = surface->hitGridVertices[corners.corner[0]];
        const mlVec& b = surface->hitGridVertices[corners.corner[1]];
        const mlVec& c = surface->hitGridVertices[corners.corner[2]];
        if (intersect::intrStaticSphereTriangle(origin, radius, &a, &b, &c) == 0) {
          continue;
        }
        if (hitList != nullptr) {
          auto* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(hitList));  // inlined by the original
          result->point = *origin;
          result->normal = {};
          SetPrimitiveTriangle(result, a, b, c);
          SetHitFields(result, kSurfaceMaskGround);
        }
        hit = 1;
      }
    }
  }

  if (((mask & ~ignoreMask) & kSurfaceMaskWater) == 0) {
    return hit;
  }
  if (origin->y - kWaterPlane > radius) {
    return hit;
  }
  if (hitList == nullptr) {
    return 1;
  }
  auto* result = static_cast<hit::HitResult_s*>(ds::dsListInsert(hitList));
  result->point = *origin;
  result->normal = {};
  SetHitFields(result, kSurfaceMaskWater);
  return 1;
}
DETIP_NATIVE(sub_822F8230, diggablesurfaceHitsTestStaticSphere);

// diggablesurfaceHitsTestMovingSphere(surface, from, to, radius, mask, ignoreMask, hit): the first contact of a sphere
// of radius moving from from to to with the half resolution hit mesh (over the quads of the swept box grown by 2
// quads) and, with water in mask and not in ignoreMask, with the water plane (y -3, as two triangles over the whole
// surface). On a contact to is moved back to where the sphere touches and hit holds the hit: for the ground the
// triangle's centroid as the point and the triangle as the primitive, for water the sphere's centre then; the normal
// in both cases the contact's. Returns 1; 0 and nothing written without a contact.
int32_t diggablesurfaceHitsTestMovingSphere(const diggablesurfaceInst_s* surface, const mlVec* from, mlVec* to, float radius, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* hit) {
  const mlVec path = *to - *from;
  const mlVec reach{radius, radius, radius};
  const mlVec low = Min(*to, *from) - reach;
  const mlVec high = Max(*to, *from) + reach;
  int32_t lowQuadX;
  int32_t lowQuadZ;
  int32_t highQuadX;
  int32_t highQuadZ;
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, &low, &lowQuadX, &lowQuadZ);
  diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, &high, &highQuadX, &highQuadZ);
  const int32_t firstX = ClampQuad(lowQuadX - 2);
  const int32_t firstZ = ClampQuad(lowQuadZ - 2);
  const int32_t lastX = ClampQuad(highQuadX + 2);
  const int32_t lastZ = ClampQuad(highQuadZ + 2);

  const ml::SphereSweep sweep{*from, path, radius};

  bool found = false;
  bool onWater = false;
  float nearest = 1.0f;
  mlVec normal{0.0f, 0.0f, 0.0f};
  mlVec point{0.0f, 0.0f, 0.0f};
  uint16_t corners[3] = {0, 0, 0};
  for (int32_t quadZ = firstZ; quadZ <= lastZ; quadZ += 2) {
    const int32_t halfZ = quadZ / 2;
    for (int32_t quadX = firstX; quadX <= lastX; quadX += 2) {
      const uint32_t quad = static_cast<uint32_t>(quadX / 2) * static_cast<uint32_t>(kHalfQuads) + static_cast<uint32_t>(halfZ);
      for (const diggablesurfaceHitTriangle_s& indices : surface->hitGridIndicesHalfResolution[quad]) {
        const mlVec& a = surface->hitGridVerticesHalfResolution[indices.corner[0]];
        const mlVec& b = surface->hitGridVerticesHalfResolution[indices.corner[1]];
        const mlVec& c = surface->hitGridVerticesHalfResolution[indices.corner[2]];
        float time;
        mlVec contactNormal;
        if (!ml::SweepSphereTriangle(sweep, a, b, c, &time, &contactNormal) || !(time < nearest || !found)) {
          continue;
        }
        found = true;
        onWater = false;
        nearest = time;
        normal = contactNormal;
        corners[0] = indices.corner[0];
        corners[1] = indices.corner[1];
        corners[2] = indices.corner[2];
      }
    }
  }

  if (((mask & ~ignoreMask) & kSurfaceMaskWater) != 0) {
    const float half = surface->width * 0.5f;
    const mlVec water[2][3] = {
        {{half, kWaterPlane, half}, {-half, kWaterPlane, -half}, {-half, kWaterPlane, half}},
        {{half, kWaterPlane, -half}, {-half, kWaterPlane, -half}, {half, kWaterPlane, half}},
    };
    for (const auto& triangle : water) {
      float time;
      mlVec contactNormal;
      if (!ml::SweepSphereTriangle(sweep, triangle[0], triangle[1], triangle[2], &time, &contactNormal) || (found && !(time < nearest))) {
        continue;
      }
      nearest = time;
      found = true;
      onWater = true;
      normal = contactNormal;
      point = *from + path * nearest;
    }
  }

  if (!found) {
    return 0;
  }
  *to = *from + path * nearest;
  if (!onWater) {
    const mlVec& a = surface->hitGridVerticesHalfResolution[corners[0]];
    const mlVec& b = surface->hitGridVerticesHalfResolution[corners[1]];
    const mlVec& c = surface->hitGridVerticesHalfResolution[corners[2]];
    SetPrimitiveTriangle(hit, a, b, c);
    point = (b + a + c) * kThird;
  }
  hit->point = point;
  hit->normal = normal;
  SetHitFields(hit, onWater ? kSurfaceMaskWater : kSurfaceMaskGround);
  return 1;
}
DETIP_NATIVE(sub_822F85D0, diggablesurfaceHitsTestMovingSphere);

// diggablesurfaceHitsUpdateHalfResolutionHitVertices(surface, minX, minZ, maxX, maxZ): the half resolution hit
// vertices over the full resolution vertex box (halved, one more on the high side, kept within 0 and 64) rebuilt from
// the full resolution ones: each takes the x and z of full resolution vertex (2 hx, 2 hz), and inside the border its y
// goes 0.8 of the way from the lowest to the highest of that vertex and the three before it (x - 1, z - 1, both), so
// the coarse mesh errs high. Border vertices copy y as it is.
void diggablesurfaceHitsUpdateHalfResolutionHitVertices(diggablesurfaceInst_s* surface, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ) {
  int32_t lastX = maxX / 2 + 1;
  if (lastX < 0) {
    lastX = 0;
  } else if (lastX > kHalfQuads) {
    lastX = kHalfQuads;
  }
  int32_t lastZ = maxZ / 2 + 1;
  if (lastZ < 0) {
    lastZ = 0;
  } else if (lastZ > kHalfQuads) {
    lastZ = kHalfQuads;
  }
  int32_t hx = minX / 2;
  if (hx > lastX) {
    return;
  }
  const int32_t firstZ = minZ / 2;
  const mlVec* full = surface->hitGridVertices;
  for (; hx <= lastX; ++hx) {
    for (int32_t hz = firstZ; hz <= lastZ; ++hz) {
      mlVec& half = surface->hitGridVerticesHalfResolution[static_cast<uint32_t>(hz) * static_cast<uint32_t>(kHalfVertices) + static_cast<uint32_t>(hx)];
      const uint32_t index = static_cast<uint32_t>(hz) * static_cast<uint32_t>(2 * kVertices) + static_cast<uint32_t>(hx) * 2u;
      if (hx == 0 || hx == kHalfQuads || hz == 0 || hz == kHalfQuads) {
        half = full[index];
        continue;
      }
      half.x = full[index].x;
      half.z = full[index].z;
      const float before = full[index - 1u].y;
      const float under = full[index - static_cast<uint32_t>(kVertices)].y;
      const float diagonal = full[index - static_cast<uint32_t>(kVertices) - 1u].y;
      const float self = full[index].y;
      const float highest = std::max(self, std::max(before, std::max(under, diagonal)));
      const float lowest = std::min(std::min(std::min(diagonal, under), before), self);
      half.y = lowest + (highest - lowest) * kHalfResolutionRaise;
    }
  }
}
DETIP_NATIVE(sub_822FA200, diggablesurfaceHitsUpdateHalfResolutionHitVertices);

}  // namespace detip::native::diggablesurface
