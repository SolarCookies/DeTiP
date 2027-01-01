// diggablesurface_dig, native: digging the surface: the dig brush (heights, then mud, grass, the fin vertices and the
// hit vertices over its box), the dig brush applied for this box (and sent to the others), for another box and over
// the points of a cursor area, the dig brush sent, the ground changed messages, and the box against the frustum.

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/obj/obj.h"
#include "lib/intersect/intersect.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

constexpr float kBrushWidening = 1.5f;      // 0x820F5AA8: the dig brush works over 1.5 times the radius it is given
constexpr float kDepthScale = 0.75f;        // 0x8212BF74: and digs three quarters of the depth
constexpr float kMaxRemoteRadius = 200.5f;  // 0x82161A30: wider brushes are not sent
constexpr uint32_t kMsgDigBrush = 66;
constexpr uint32_t kMsgGroundLevelChanged = 336;

// The dig brush's modes (meApplyBrush's mode; 2 and above 4 do nothing).
constexpr uint32_t kDigModeLower = 0;    // dig down by the dome, to -depth at most
constexpr uint32_t kDigModeRaise = 1;    // raise by the dome, to +height at most
constexpr uint32_t kDigModeFlatten = 3;  // set to 0
constexpr uint32_t kDigModeCutDown = 4;  // heights above 0 set to 0

constexpr float kOuterBoxScale = 3.0f;                                   // 0x8212B3DC: the box worked on is 3 radii wide
constexpr float kRingScale = std::bit_cast<float>(0x3FA66666u);          // 1.3, 0x821300B0: long grass cleared out to here
constexpr float kDigRate = std::bit_cast<float>(0x3F266666u);            // 0.65, 0x82161190: of the dome per brush
constexpr float kUnderwater = -2.5f;                                     // 0x82161A78: no grass below
constexpr float kNeighbourAverage = std::bit_cast<float>(0x3E4CCCCDu);   // 0.2, 0x820C92DC: five heights averaged
constexpr float kAreaBrushRadius = 6.0f;                                 // 0x821319B0
constexpr double kAreaDepthScale = 0.75;                                 // 0x82161AC0
constexpr float kNotifyOuterScale = std::bit_cast<float>(0x3FE66666u);   // 1.8, 0x82161874

// The ground level changed message (336) as the original builds it in its frame: the id, then the flag at +4.
struct GroundLevelChangedMsg {
  obj::objMsg_s header;
  uint32_t flag;
  uint32_t unknown_08[2];
};

// The water vertices of a box: heights at or below -2.95 (shallow above -7.95, deep at or below).
struct WaterCount {
  uint32_t shallow = 0;
  uint32_t deep = 0;
};

WaterCount CountWater(const diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1) {
  WaterCount count;
  for (int32_t z = z0; z <= z1; ++z) {
    for (int32_t x = x0; x <= x1; ++x) {
      const float height = surface->field.heightField[Vertex(x, z)];
      if (height > kWaterHeight) {
        continue;
      }
      if (height > kDeepWaterHeight) {
        ++count.shallow;
      } else {
        ++count.deep;
      }
    }
  }
  return count;
}

// Flatten and cut down on dried ground: makeDryGround keeps it dried (1), else the grass on it goes and it is dried no
// more. The dried grass count was already taken down for it either way (a retail quirk).
void FlattenDriedGround(diggablesurfaceInst_s* surface, uint32_t vertex, uint32_t makeDryGround) {
  diggableSurfaceField_s& field = surface->field;
  float& dried = field.driedGroundField[vertex];
  if (makeDryGround != 0) {
    dried = 1.0f;
    return;
  }
  if (dried > 0.0f) {
    field.grassLengthField[vertex] = 0.0f;
    field.longGrassLengthField[vertex] = 0.0f;
  }
  dried = 0.0f;
}

// A dug vertex loses its short grass (and the counts follow).
void ClearShortGrass(diggablesurfaceInst_s* surface, uint32_t vertex) {
  float& grass = surface->field.grassLengthField[vertex];
  if (!(grass > 0.0f)) {
    return;
  }
  grass = 0.0f;
  --surface->numVerticesWithGrass;
  if (surface->field.driedGroundField[vertex] > 0.0f) {
    --surface->numVerticesWithDriedGrass;
  }
}

// A muddy vertex loses its long grass and its short grass (the counts follow).
void ClearShortGrassUnderMud(diggablesurfaceInst_s* surface, uint32_t vertex) {
  const float grass = surface->field.grassLengthField[vertex];
  surface->field.longGrassLengthField[vertex] = 0.0f;
  if (grass > 0.0f) {
    ClearShortGrass(surface, vertex);
  }
}

// A box corner (a vertex) as the world position the brushes hand back: x and z of the vertex, the clamped height.
void WriteBoxCorner(const diggablesurfaceInst_s* surface, mlVec* out, int32_t x, int32_t z) {
  const float widthX = surface->width;
  out->x = VertexToWorld(x, widthX, widthX * 0.5f);
  const float height = surface->field.heightField[Vertex(x, z)];
  out->y = height;
  const float width = surface->width;
  out->y = ClampHeight(height);
  out->z = VertexToWorld(z, width, width * 0.5f);
}

// The dig brush's ending, shared by both brushes: the ground changed message for the box, the A* nodes over it, and
// the tag counts invalidated.
void FinishDigBrush(diggablesurfaceInst_s* surface, const mlVec* centre, const mlVec* boxMin, const mlVec* boxMax, uint32_t flag, float radius) {
  diggablesurfaceDigNotifyGroundChanged(surface, centre, *boxMin, *boxMax, flag, radius);
  diggablesurfaceAStarUpdateXZBox(surface, boxMin, boxMax, 1, 1);
  surface->tagCountCacheInvalid = 1;
}

}  // namespace

// diggablesurfaceDigApplyRemoteBrush(surface, x, z, radius, height, depth, mode, smooth, flag): the dig brush another
// box sent, applied here: meApplyBrush over 1.5 times the radius and three quarters of the depth (no dry ground, the
// fin vertex buffer locked by it), then the ground changed message (flag goes into it), the A* nodes and the tag
// counts.
void diggablesurfaceDigApplyRemoteBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag) {
  const float widened = radius * kBrushWidening;
  const mlVec centre{x, 0.0f, z};
  mlVec boxMin;
  mlVec boxMax;
  meApplyBrush(surface, x, z, widened, height, depth * kDepthScale, mode, smooth, &boxMin, &boxMax, 0, flag, 1);  // flag in the slot meApplyBrush does not read
  FinishDigBrush(surface, &centre, &boxMin, &boxMax, flag, widened);
}
DETIP_NATIVE(sub_822EFF10, diggablesurfaceDigApplyRemoteBrush);

// diggablesurfaceDigApplyLocalBrush(surface, sphere, radius, height, depth, mode, smooth, flag, makeDryGround, unused,
// lock): the dig brush of this box: sent to the others with the radius as given, then applied as the remote brush is
// (1.5 times the radius, three quarters of the depth). makeDryGround leaves dried ground for modes 3 and 4 instead of
// clearing it; lock locks the fin vertex buffer around the brush.
void diggablesurfaceDigApplyLocalBrush(diggablesurfaceInst_s* surface, const mlVec* sphere, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag, uint32_t makeDryGround, uint32_t unused, uint32_t lock) {
  const float widened = radius * kBrushWidening;
  diggablesurface_meApplyBrushRemotely(sphere->x, sphere->z, radius, height, depth, mode, smooth, flag);
  mlVec boxMin;
  mlVec boxMax;
  meApplyBrush(surface, sphere->x, sphere->z, widened, height, depth * kDepthScale, mode, smooth, &boxMin, &boxMax, makeDryGround, flag, lock);
  FinishDigBrush(surface, sphere, &boxMin, &boxMax, flag, widened);
}
DETIP_NATIVE(sub_822EFFE0, diggablesurfaceDigApplyLocalBrush);

// meApplyBrush(surface, x, z, radius, height, depth, mode, smooth, boxMin, boxMax, makeDryGround, unused, lock): the
// dig brush. Over the vertices of the box three radii around (x, z) (one vertex wider, on the grid):
//
// 1. Heights, within radius (the surface's border vertices never): Lower takes 0.65 * sqrt(radius^2 - d^2) off, to
//    -depth at most; Raise adds the same, to +height at most (neither on excluded vertices); Flatten sets the height
//    to 0 and CutDown takes heights above 0 to 0, both handling dried ground (makeDryGround). Between radius and 1.3
//    radii Flatten and CutDown take grass and long grass off dried ground.
// 2. Mud, grass and the hit mesh over the whole box: every vertex not on dried ground has its mud generated; with mud
//    it loses grass and long grass (and with Lower sand and snow). Inside the radius box (the vertices of x -+ radius,
//    z -+ radius, one wider) each height takes the world height of its vertex, averaged with its four neighbours when
//    smooth (excluded vertices keep theirs), and grass goes from vertices under water. Every vertex's fin vertex
//    (height, normal, long grass and dried bytes) and hit vertex are rewritten.
// 3. The fin vertex buffer unlocked when this locked it, the heights filtered over the box two wider, the attribute
//    and fin dirty rectangles and the half resolution hit vertices updated, the shallow and deep water counts moved by
//    what changed, the box corners written to boxMin and boxMax when given, and the snow area marked for rebuilding.
void meApplyBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, mlVec* boxMin, mlVec* boxMax, uint32_t makeDryGround, uint32_t unused, uint32_t lock) {
  diggableSurfaceField_s& field = surface->field;
  const garden::gardenMain_s* garden = surface->garden;
  diggablesurfaceFinVertex_s* finData = nullptr;  // what LockVB leaves alone when the buffer is locked already
  const float outer = radius * kOuterBoxScale;
  const float maxHalfWidth = static_cast<float>(garden::gardenMainGetMaxHalfSize(garden));
  surface->fieldsDirty = 1;
  const float ring = radius * kRingScale;
  int32_t outerLowX;
  int32_t outerLowZ;
  int32_t outerHighX;
  int32_t outerHighZ;
  int32_t innerLowX;
  int32_t innerLowZ;
  int32_t innerHighX;
  int32_t innerHighZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x - outer), Int(z - outer), &outerLowX, &outerLowZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(outer + x), Int(outer + z), &outerHighX, &outerHighZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x - radius), Int(z - radius), &innerLowX, &innerLowZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x + radius), Int(z + radius), &innerHighX, &innerHighZ);
  const int32_t x0 = ClampVertex(outerLowX - 1);
  const int32_t z0 = ClampVertex(outerLowZ - 1);
  const int32_t x1 = ClampVertex(outerHighX + 1);
  const int32_t z1 = ClampVertex(outerHighZ + 1);
  const int32_t innerX0 = ClampVertex(innerLowX - 1);
  const int32_t innerZ0 = ClampVertex(innerLowZ - 1);
  const int32_t innerX1 = ClampVertex(innerHighX + 1);
  const int32_t innerZ1 = ClampVertex(innerHighZ + 1);
  const WaterCount before = CountWater(surface, x0, z0, x1, z1);

  // 1. Heights.
  for (int32_t vz = z0; vz <= z1; ++vz) {
    const float xOffset = maxHalfWidth + x;
    const float zOffset = maxHalfWidth + z;
    const float row = static_cast<float>(vz);
    for (int32_t vx = x0; vx <= x1; ++vx) {
      const float width = surface->width;
      const float toGrid = kVerticesPerSide / width;
      const float cellSize = width * kOneOverGridVertices;
      const float fx = static_cast<float>(vx) - xOffset * toGrid + 0.5f;
      const float fz = row - zOffset * toGrid + 0.5f;
      const float distance = std::sqrt(fx * fx + fz * fz) * cellSize;
      const bool border = vx == 0 || vz == 0 || vx == kLastVertex || vz == kLastVertex;
      const uint32_t vertex = Vertex(vx, vz);
      float& ground = field.heightField[vertex];
      if (distance < radius && !border) {
        const bool excluded = field.exclusionField[vertex] != 0;
        switch (mode) {
          case kDigModeLower: {
            if (excluded) {
              break;
            }
            const float floor = -depth;
            const float current = ground;
            if (!(current > floor)) {
              break;
            }
            const float dome = std::sqrt(radius * radius - distance * distance);
            const float lowered = current - dome * kDigRate;
            ground = lowered;
            if (lowered < floor) {
              ground = floor;
            }
            break;
          }
          case kDigModeRaise: {
            if (excluded) {
              break;
            }
            const float current = ground;
            if (!(current < height)) {
              break;
            }
            const float dome = std::sqrt(radius * radius - distance * distance);
            const float raised = current + dome * kDigRate;
            ground = raised;
            if (raised > height) {
              ground = height;
            }
            break;
          }
          case kDigModeFlatten: {
            const float grass = field.grassLengthField[vertex];
            ground = 0.0f;
            if (grass > 0.0f && field.driedGroundField[vertex] > 0.0f) {
              --surface->numVerticesWithDriedGrass;
            }
            FlattenDriedGround(surface, vertex, makeDryGround);
            break;
          }
          case kDigModeCutDown: {
            ground = std::min(ground, 0.0f);
            if (field.grassLengthField[vertex] > 0.0f && field.driedGroundField[vertex] > 0.0f) {
              --surface->numVerticesWithDriedGrass;
            }
            FlattenDriedGround(surface, vertex, makeDryGround);
            break;
          }
          default:
            break;
        }
      } else if (distance < ring && !border && static_cast<int32_t>(mode) >= static_cast<int32_t>(kDigModeFlatten) && static_cast<int32_t>(mode) <= static_cast<int32_t>(kDigModeCutDown)) {
        if (field.driedGroundField[vertex] > 0.0f) {
          field.grassLengthField[vertex] = 0.0f;
          field.longGrassLengthField[vertex] = 0.0f;
        }
      }
    }
  }

  // 2. Mud, grass, the fin vertices and the hit vertices.
  if (lock != 0) {
    diggableSurfaceLockVB(surface, surface->finIndex, &finData);
  } else {
    finData = surface->finLockedData[surface->finIndex];
  }
  for (int32_t vz = z0; vz <= z1; ++vz) {
    const float zAlong = static_cast<float>(vz) * kPerVertex;
    for (int32_t vx = x0; vx <= x1; ++vx) {
      const uint32_t vertex = Vertex(vx, vz);
      float& ground = field.heightField[vertex];
      float& longGrass = field.longGrassLengthField[vertex];
      float& dried = field.driedGroundField[vertex];
      if (dried == 0.0f) {
        diggableSurfaceGenerateMud(surface, vx, vz);
        if (field.mudField[vertex] > 0.0f) {
          ClearShortGrassUnderMud(surface, vertex);
          if (mode == kDigModeLower) {
            field.sandField[vertex] = 0.0f;
            field.snowField[vertex] = 0.0f;
          }
        }
      }
      diggablesurfaceFinVertex_s* fin = FinVertex(finData, vx, vz);
      const bool border = vx == 0 || vz == 0 || vx == kLastVertex || vz == kLastVertex;
      if (!border && vz >= innerZ0 && vz <= innerZ1 && vx >= innerX0 && vx <= innerX1) {
        mlVec here;
        diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, vx, vz, &here);
        float y;
        if (smooth != 0) {
          mlVec right;
          mlVec left;
          mlVec far;
          mlVec near;
          diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, vx + 1, vz, &right);
          diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, vx - 1, vz, &left);
          diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, vx, vz + 1, &far);
          diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, vx, vz - 1, &near);
          y = ((((near.y + far.y) + left.y) + right.y) + here.y) * kNeighbourAverage;
        } else {
          y = here.y;
        }
        if (field.exclusionField[vertex] == 0) {
          ground = y;
        }
        if (ground < kUnderwater) {
          ClearShortGrass(surface, vertex);
          longGrass = std::min(longGrass, 0.0f);
        }
        if (fin != nullptr) {
          fin->position.y = y;
        }
      }
      uint32_t normal;
      uint32_t binormal;
      uint32_t tangent;
      diggablesurfaceInstCalculateCompressedNBT(surface, vx, vz, &normal, &binormal, &tangent);
      if (fin != nullptr) {
        fin->normal = normal;
        fin->longGrass = FieldByte(longGrass);
        fin->dried = FieldByte(dried);
      }
      mlVec& hit = surface->hitGridVertices[CrossVertex(vx, vz)];
      const float widthX = surface->width;
      hit.x = VertexToWorld(vx, widthX, widthX * 0.5f);
      const float newHeight = ground;
      hit.y = newHeight;
      const float width = surface->width;
      hit.z = zAlong * width - width * 0.5f;
      hit.y = ClampHeight(newHeight);
    }
  }

  // 3. The fin vertex buffer unlocked (inlined by the original), the box filtered and marked, the water counts.
  if (lock != 0) {
    diggableSurfaceUnlockVB(surface, surface->finIndex);
  }
  diggablesurfaceInstFilterBox(surface, x0 - 2, z0 - 2, x1 + 2, z1 + 2);
  diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(surface, x0, z0, x1, z1);
  diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1);
  diggablesurfaceHitsUpdateHalfResolutionHitVertices(surface, x0, z0, x1, z1);
  const WaterCount after = CountWater(surface, x0, z0, x1, z1);
  const uint32_t shallowNow = surface->numVerticesShallowWater;
  surface->numVerticesDeepWater += after.deep - before.deep;
  surface->numVerticesShallowWater = (shallowNow - before.shallow) + after.shallow;
  if (boxMin != nullptr) {
    WriteBoxCorner(surface, boxMin, x0, z0);
  }
  if (boxMax != nullptr) {
    WriteBoxCorner(surface, boxMax, x1, z1);
  }
  surface->snowAreaFieldDirty = 1;
}
DETIP_NATIVE(sub_822F00F8, meApplyBrush);

// diggablesurface_meApplyBrushRemotely(x, z, radius, height, depth, mode, smooth, flag): the dig brush sent to the
// other boxes (message 66), by the host or a box alone, for a radius under 200.5.
void diggablesurface_meApplyBrushRemotely(float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag) {
  if (!IsHostingOrAlone(live::liveSessionsGetGroupZero()) || !(radius < kMaxRemoteRadius)) {
    return;
  }
  void* buffer = live::meLiveMsgsInstGetDataBuffer(1);
  const uint32_t size = diggablesurfaceNetDigTo(buffer, x, z, radius, height, depth, mode, smooth, flag);
  live::liveSessionSendMessage(0, 2, 0xFFFFFFFFu, 1, kMsgDigBrush, 6, 0, buffer, size);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822F0E28, diggablesurface_meApplyBrushRemotely);

// diggablesurfaceDigApplyAreaBrush(surface, points, count, height, depthScale, mode, ..., boxMin, boxMax) (name
// proposed): the dig brush of a cursor area (cursorAreaRasterizeAndApplyAction's flatten and pond actions):
// meApplyBrush of radius 6 at each of the points with smoothing, 0.75 of depthScale as the depth and the fin vertex
// buffer already locked by the caller, then the ground changed message and the A* nodes over the area's box, and the
// tag counts. Nothing is sent to the other boxes here. The five arguments between mode and boxMin are never read and
// left out.
void diggablesurfaceDigApplyAreaBrush(diggablesurfaceInst_s* surface, const mlVec* points, uint32_t count, float height, float depthScale, uint32_t mode, const mlVec* boxMin, const mlVec* boxMax) {
  if (count != 0) {
    const float depth = static_cast<float>(static_cast<double>(depthScale) * kAreaDepthScale);
    const mlVec* point = points;
    for (uint32_t left = count; left != 0; --left, ++point) {
      meApplyBrush(surface, point->x, point->z, kAreaBrushRadius, height, depth, mode, 1, nullptr, nullptr, 0, 1, 0);
    }
  }
  diggablesurfaceDigNotifyGroundChangedInBox(surface, boxMin, boxMax);
  diggablesurfaceAStarUpdateXZBox(surface, boxMin, boxMax, 1, 1);
  surface->tagCountCacheInvalid = 1;
}
DETIP_NATIVE(sub_822F0F48, diggablesurfaceDigApplyAreaBrush);

// diggablesurfaceDigNotifyGroundChangedInBox(surface, boxMin, boxMax) (name proposed): the surface modified message for
// the box (with its world coordinates truncated to whole units, not vertex coordinates: a retail quirk), and the ground
// level changed message (336) to every object within half the box's diagonal of its centre.
void diggablesurfaceDigNotifyGroundChangedInBox(diggablesurfaceInst_s* surface, const mlVec* boxMin, const mlVec* boxMax) {
  const int32_t maxZ = Int(boxMax->z);
  const int32_t minZ = Int(boxMin->z);
  const int32_t maxX = Int(boxMax->x);
  const int32_t minX = Int(boxMin->x);
  support::supportPinataMsg_Send_DiggableSurface_Modified(SceneOf(surface), minX, minZ, maxX, maxZ);
  const mlVec delta = *boxMax - *boxMin;
  const float sumX = boxMin->x + boxMax->x;
  const float sumZ = boxMin->z + boxMax->z;
  app::appScene_s* scene = SceneOf(surface);
  const mlVec centre{sumX * 0.5f, 0.0f, sumZ * 0.5f};
  const float reach = Length(delta) * 0.5f;
  GroundLevelChangedMsg msg;
  obj::objMsgInit(&msg.header, kMsgGroundLevelChanged);
  msg.flag = 1;
  scene::sceneObjMsgSendToAllInRadius(scene, &msg, &centre, reach, reach);
}
DETIP_NATIVE(sub_822F1050, diggablesurfaceDigNotifyGroundChangedInBox);

// diggablesurfaceDigNotifyGroundChanged(surface, centre, boxMin, boxMax, flag, radius) (name proposed): the surface
// modified message over the vertices of the box (the boxes come by value), and the ground level changed message (336,
// flag at its +4) to every object within 1.8 radii of the centre (1.5 radii the second reach).
void diggablesurfaceDigNotifyGroundChanged(diggablesurfaceInst_s* surface, const mlVec* centre, mlVec boxMin, mlVec boxMax, uint32_t flag, float radius) {
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(boxMin.x), Int(boxMin.z), &x0, &z0);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(boxMax.x), Int(boxMax.z), &x1, &z1);
  support::supportPinataMsg_Send_DiggableSurface_Modified(SceneOf(surface), x0, z0, x1, z1);
  const mlVec position{centre->x, 0.0f, centre->z};
  app::appScene_s* scene = SceneOf(surface);
  GroundLevelChangedMsg msg;
  obj::objMsgInit(&msg.header, kMsgGroundLevelChanged);
  msg.flag = flag;
  scene::sceneObjMsgSendToAllInRadius(scene, &msg, &position, radius * kNotifyOuterScale, radius * kBrushWidening);
}
DETIP_NATIVE(sub_822F1160, diggablesurfaceDigNotifyGroundChanged);

// diggableSurfaceIsBoxInGsFrustum(min, max, gs): whether the box touches the graphics state's frustum.
uint32_t diggableSurfaceIsBoxInGsFrustum(const mlVec* min, const mlVec* max, gs::gsState_s* gs) {
  return intersect::intrStaticFrustumAABBInexact(gs::gsStateGetFrustum(gs), min, max, gs::gsStateGetFrustumCullPlane(gs)) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822F2110, diggableSurfaceIsBoxInGsFrustum);

}  // namespace detip::native::diggablesurface
