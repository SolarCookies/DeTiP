// diggablesurface_grass, native: the surface's grass and water: the grass brush (short and long grass grown, cut and
// cleared in a radius), the grass brush sent to the other boxes, long grass kept out from under objects and off the
// garden's edge, the long grass fin bytes rebuilt over a box, the water plane's height and quad, and which objects the
// water reflects; the projected decal and the water's aspect constant, through the render device interface
// (game/draw/draw_device_pending.h).

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/app/app_scene.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/diggablesurface/diggablesurface_last_pending.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/draw/draw_device_pending.h"
#include "game/draw/draw_pending.h"
#include "game/modding/packets/ground_layer.h"
#include "game/scene/scene_types.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

constexpr double kWavePhase = 0.0;                                // 0x82161220
constexpr float kWaveHeight = std::bit_cast<float>(0x3D4CCCCDu);  // 0.05, 0x820CC434
constexpr float kWaterDepth = 3.0f;                               // 0x8212B3DC

// The wave: the sine of a phase that is always 0, as the original computes it (through the guest C runtime's sin,
// whose sine of 0 is 0 exactly, as the host's is).
double Wave() {
  return std::sin(kWavePhase);
}

// The grass brush's modes.
constexpr uint32_t kGrassModeSpread = 0;  // grow the grass already there by the falloff
constexpr uint32_t kGrassModeGrow = 1;    // grow grass by the falloff
constexpr uint32_t kGrassModeFill = 2;    // grow grass by 1 everywhere in the radius
constexpr uint32_t kGrassModeClear = 3;   // remove the grass in the radius

// The grass brush's mask: which grass it works on.
constexpr uint32_t kGrassMaskShort = 1;        // short grass (grassLengthField)
constexpr uint32_t kGrassMaskLong = 2;         // long grass (longGrassLengthField and the fin vertex buffer)
constexpr uint32_t kGrassMaskLongOnShort = 4;  // long grass, only where short grass grows
constexpr uint32_t kGrassMaskDried = 8;        // short grass on dried ground (counted as dried grass)
constexpr uint32_t kGrassMaskShortOrDried = kGrassMaskShort | kGrassMaskDried;
constexpr uint32_t kGrassMaskAnyLong = kGrassMaskLong | kGrassMaskLongOnShort;

constexpr double kFalloffAtEdge = std::bit_cast<double>(0x3FB99999A0000000ull);  // 0.1 as a float, 0x82161A80
constexpr float kGrassMax = std::bit_cast<float>(0x3F8020C5u);                   // 1.001, 0x82161A7C
constexpr float kUnderwater = -2.5f;                                             // 0x82161A78: no grass grows below
constexpr float kMaxRemoteRadius = 200.5f;                                       // 0x82161A30: wider brushes are not sent
constexpr uint32_t kMsgGrassBrush = 68;

// The objects long grass does not grow under: avatar types 18, 24, 27 and 41, by their interact volumes.
constexpr uint32_t kSurfaceMaskInteract = 1024;

bool IsLongGrassFreeObject(uint32_t type) {
  return type == 18 || type == 24 || type == 27 || type == 41;
}

}  // namespace

// reflectionGetWaterPlaneY(): the water plane's height: the wave times 0.05, less 3.
float reflectionGetWaterPlaneY() {
  const double wave = Wave();
  return static_cast<float>(wave) * kWaveHeight - kWaterDepth;
}
DETIP_NATIVE(sub_822F5328, reflectionGetWaterPlaneY);

// diggableSurfaceBuildWaterQuad(surface, quad): the four corners of the water quad over the whole surface, at the
// water plane's height.
void diggableSurfaceBuildWaterQuad(const diggablesurfaceInst_s* surface, mlVec* quad) {
  const double wave = Wave();
  const float size = surface->width;
  const float high = size * 0.5f;
  const float y = static_cast<float>(wave) * kWaveHeight - kWaterDepth;
  quad[3].x = high;
  quad[3].y = y;
  quad[3].z = high;
  const float low = size * -0.5f;
  quad[2].x = low;
  quad[2].y = y;
  quad[2].z = high;
  quad[1].x = low;
  quad[1].y = y;
  quad[1].z = low;
  quad[0].x = high;
  quad[0].y = y;
  quad[0].z = low;
}
DETIP_NATIVE(sub_822F5368, diggableSurfaceBuildWaterQuad);

// reflectionIsObjectCategoryReflected(avatar): whether the water reflects the avatar, by its type: types 0, 2, 4, 6,
// 13, 18, 27 and 41, and type 5 with the tags 1074, 1076 and 1091.
uint32_t reflectionIsObjectCategoryReflected(const avatar::avatarInst_s* avatar) {
  switch (avatar::avatarInstGetType(avatar)) {
    case 0:
    case 2:
    case 4:
    case 6:
    case 13:
    case 18:
    case 27:
    case 41:
      return 1;
    case 5: {
      const int32_t tag = avatar::avatarInstGetTag(avatar);
      return tag == 1074 || tag == 1076 || tag == 1091 ? 1u : 0u;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_822F5AE0, reflectionIsObjectCategoryReflected);

// diggablesurfaceUpdateLongGrassXZBox(surface, x0, z0, x1, z1, lock) (name from the beta): the dried ground and long
// grass bytes of every fin vertex in the box rewritten from the fields, the fin vertex buffer locked around it when
// asked (else its data kept from an earlier lock).
void diggablesurfaceUpdateLongGrassXZBox(diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1, uint32_t lock) {
  diggablesurfaceFinVertex_s* data = nullptr;  // what LockVB leaves alone when the buffer is locked already
  if (lock != 0) {
    diggableSurfaceLockVB(surface, surface->finIndex, &data);
  } else {
    data = surface->finLockedData[surface->finIndex];
  }
  for (int32_t z = z0; z <= z1; ++z) {
    for (int32_t x = x0; x <= x1; ++x) {
      diggablesurfaceFinVertex_s* fin = FinVertex(data, x, z);
      if (fin == nullptr) {
        continue;
      }
      fin->dried = FieldByte(surface->field.driedGroundField[Vertex(x, z)]);
      fin->longGrass = FieldByte(surface->field.longGrassLengthField[Vertex(x, z)]);
    }
  }
  if (lock != 0) {
    diggableSurfaceUnlockVB(surface, surface->finIndex);
  }
}
DETIP_NATIVE(sub_822F6298, diggablesurfaceUpdateLongGrassXZBox);

// meApplyGrassBrush(surface, x, z, radius, mode, mask, lock, instant) (IDA: diggableSurfaceApplyBrush; the beta's
// meApplyGrassBrush): grass grown, spread or cleared over the vertices within radius of (x, z).
//
// The falloff is 0.1 ^ (d^2 / radius^2): 1 at the centre, 0.1 at the edge. Grow takes that (at most 1) and Spread its
// negative (at least -1), times the scene's frames this tick unless instant; Fill takes 1. The box worked on is the
// vertices of (x -+ radius, z -+ radius) one wider, with world coordinates truncated to whole units first. Vertices
// with mud take no Grow or Fill; Grow and Fill also skip vertices under water (height below -2.5), on dried ground and
// on the garden's current edge lines. Long grass never grows on excluded vertices, but Clear removes it there too.
// mask & 6 (long grass) patches the fin vertex buffer: locked here when lock is set, else already locked by the
// caller. Afterwards the A* nodes, the attribute and fin dirty rectangles and the surface modified message cover the
// box, and the snow area is marked for rebuilding.
void meApplyGrassBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t mode, uint32_t mask, uint32_t lock, uint32_t instant) {
  diggableSurfaceField_s& field = surface->field;
  const garden::gardenMain_s* garden = surface->garden;
  diggablesurfaceFinVertex_s* finData = nullptr;  // what LockVB leaves alone when the buffer is locked already
  const float halfWidth = static_cast<float>(garden::gardenMainGetHalfSize(garden));
  const float maxHalfWidth = static_cast<float>(garden::gardenMainGetMaxHalfSize(garden));
  const double logEdge = libcmt::log(kFalloffAtEdge);
  const float falloff = -(static_cast<float>(logEdge) / (radius * radius));
  const float rate = SceneFramesThisTick(garden::gardenMainGetScene(garden));
  surface->fieldsDirty = 1;

  // The box (one vertex wider than the radius, on the grid) and the garden's current edge lines.
  int32_t lowX;
  int32_t lowZ;
  int32_t highX;
  int32_t highZ;
  int32_t edgeLow;
  int32_t edgeHigh;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x - radius), Int(z - radius), &lowX, &lowZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x + radius), Int(z + radius), &highX, &highZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(-halfWidth), Int(halfWidth), &edgeLow, &edgeHigh);
  const int32_t x0 = ClampVertex(lowX - 1);
  const int32_t z0 = ClampVertex(lowZ - 1);
  const int32_t x1 = ClampVertex(highX + 1);
  const int32_t z1 = ClampVertex(highZ + 1);

  const uint32_t longGrassMask = mask & kGrassMaskAnyLong;
  if (longGrassMask != 0) {
    if (lock != 0) {
      diggableSurfaceLockVB(surface, surface->finIndex, &finData);
    } else {
      finData = surface->finLockedData[surface->finIndex];
    }
  }
  const auto setFinLongGrass = [&](int32_t vx, int32_t vz, uint8_t value) {
    if (diggablesurfaceFinVertex_s* fin = FinVertex(finData, vx, vz); fin != nullptr) {
      fin->longGrass = value;
    }
  };

  const float xOffset = maxHalfWidth + x;
  const float zOffset = maxHalfWidth + z;
  const bool pours = mode == kGrassModeGrow || mode == kGrassModeFill;
  const modding::packets::FieldWrite write(surface, {x0, z0, x1, z1}, modding::packets::PourDisc{.x = xOffset, .z = zOffset, .radius = radius, .bases = {pours && (mask & kGrassMaskShortOrDried) != 0, pours && longGrassMask != 0, false, false}});  // native only: whose grass it is
  for (int32_t vz = z0; vz <= z1; ++vz) {
    const float row = static_cast<float>(vz);
    for (int32_t vx = x0; vx <= x1; ++vx) {
      const uint32_t vertex = Vertex(vx, vz);
      const float width = surface->width;
      const float toGrid = kVerticesPerSide / width;
      const float mud = field.mudField[vertex];
      const float cellSize = width * kOneOverGridVertices;
      const float fx = static_cast<float>(vx) - xOffset * toGrid + 0.5f;
      const float fz = row - zOffset * toGrid + 0.5f;
      const float distance = std::sqrt(fx * fx + fz * fz) * cellSize;
      if (mud > 0.0f && mode != kGrassModeSpread && mode != kGrassModeClear) {
        continue;
      }
      const bool included = field.exclusionField[vertex] == 0;
      if (!(distance < radius)) {
        continue;
      }
      float& grass = field.grassLengthField[vertex];
      float& longGrass = field.longGrassLengthField[vertex];
      const float dried = field.driedGroundField[vertex];
      switch (mode) {
        case kGrassModeSpread: {
          const double grown = libcmt::exp(static_cast<double>(-((distance * distance) * falloff)));
          // The negative of the falloff: taking it off the grass adds to it (the "<= 0" paths below cannot be reached
          // for a finite falloff, a retail quirk kept as is).
          float amount = -static_cast<float>(grown);
          amount = std::max(amount, -1.0f);
          if (instant == 0) {
            amount *= rate;
          }
          if ((mask & kGrassMaskShortOrDried) != 0 && grass > 0.0f) {
            const float left = grass - amount;
            grass = left;
            if (!(left > 0.0f)) {
              bool cleared = false;
              if ((mask & kGrassMaskDried) != 0 && dried > 0.0f) {
                --surface->numVerticesWithDriedGrass;
                cleared = true;
              }
              if ((mask & kGrassMaskShort) != 0 || cleared) {
                grass = 0.0f;
                --surface->numVerticesWithGrass;
              }
            }
          }
          if (longGrassMask == 0) {
            continue;
          }
          if (included && longGrass > 0.0f) {
            const float left = longGrass - amount;
            longGrass = left;
            if (!(left > 0.0f)) {
              longGrass = 0.0f;
            }
            setFinLongGrass(vx, vz, FieldByte(longGrass));
          }
          break;
        }
        case kGrassModeGrow:
        case kGrassModeFill: {
          float amount = 1.0f;
          if (mode == kGrassModeGrow) {
            const double grown = libcmt::exp(static_cast<double>(-((distance * distance) * falloff)));
            amount = static_cast<float>(grown);
            amount = std::min(amount, 1.0f);
            if (instant == 0) {
              amount *= rate;
            }
          }
          if (field.heightField[vertex] < kUnderwater) {
            break;
          }
          if (!(dried == 0.0f)) {
            break;
          }
          if (vx == edgeLow || vx == edgeHigh || vz == edgeLow || vz == edgeHigh) {
            break;
          }
          if ((mask & kGrassMaskShortOrDried) != 0) {
            if (grass == 0.0f && amount > 0.0f) {
              ++surface->numVerticesWithGrass;
              if ((mask & kGrassMaskDried) != 0 && dried > 0.0f) {
                ++surface->numVerticesWithDriedGrass;
              }
            }
            const float grownGrass = grass + amount;
            grass = grownGrass;
            if (grownGrass > kGrassMax) {
              grass = kGrassMax;
            }
            if (grownGrass > 0.0f) {
              // Grass covers the sand and the snow.
              field.snowField[vertex] = 0.0f;
              field.sandField[vertex] = 0.0f;
            }
          }
          if ((mask & kGrassMaskLong) != 0 && included) {
            const float grownLong = amount + longGrass;
            longGrass = grownLong;
            if (grownLong > kGrassMax) {
              longGrass = kGrassMax;
            }
            setFinLongGrass(vx, vz, FieldByte(longGrass));
          }
          if ((mask & kGrassMaskLongOnShort) != 0 && included && grass > 0.0f) {
            const float grownLong = amount + longGrass;
            longGrass = grownLong;
            if (grownLong > kGrassMax) {
              longGrass = kGrassMax;
            }
            setFinLongGrass(vx, vz, FieldByte(longGrass));
          }
          break;
        }
        case kGrassModeClear: {
          if ((mask & kGrassMaskShortOrDried) != 0 && grass > 0.0f) {
            bool cleared = false;
            if ((mask & kGrassMaskDried) != 0 && dried > 0.0f) {
              --surface->numVerticesWithDriedGrass;
              cleared = true;
            }
            if ((mask & kGrassMaskShort) != 0 || cleared) {
              grass = 0.0f;
              --surface->numVerticesWithGrass;
            }
          }
          if (longGrassMask == 0) {
            continue;
          }
          if (longGrass > 0.0f) {
            longGrass = 0.0f;
            setFinLongGrass(vx, vz, 0);
          }
          break;
        }
        default:
          break;
      }
      if (longGrassMask != 0) {
        if (diggablesurfaceFinVertex_s* fin = FinVertex(finData, vx, vz); fin != nullptr) {
          fin->dried = FieldByte(dried);
        }
      }
    }
  }

  if (longGrassMask != 0) {
    if (lock != 0) {
      diggableSurfaceUnlockVB(surface, surface->finIndex);
    }
    if (mode == kGrassModeGrow) {
      meSuppressLongGrassUnderObjects(surface, x, z, radius, lock);
    }
  }

  // The A* nodes over the box, from the height at its first corner to the height at its last.
  const float width = surface->width;
  const float half = width * 0.5f;
  mlVec min;
  mlVec max;
  min.y = ClampHeight(field.heightField[Vertex(x0, z0)]);
  max.y = ClampHeight(field.heightField[Vertex(x1, z1)]);
  max.z = VertexToWorld(z1, width, half);
  max.x = VertexToWorld(x1, width, half);
  min.x = VertexToWorld(x0, width, half);
  min.z = VertexToWorld(z0, width, half);
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, 0, 1);
  diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(surface, x0, z0, x1, z1);
  diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1);
  support::supportPinataMsg_Send_DiggableSurface_Modified(SceneOf(surface), x0, z0, x1, z1);
  surface->snowAreaFieldDirty = 1;
}
DETIP_NATIVE(sub_822F65B0, meApplyGrassBrush);

// meApplyGrassRemoteBrush(x, z, radius, mode, mask, flag): the grass brush sent to the other boxes (message 68), by the
// host or a box alone, for a radius under 200.5.
void meApplyGrassRemoteBrush(float x, float z, float radius, uint32_t mode, uint32_t mask, uint32_t flag) {
  if (!IsHostingOrAlone(live::liveSessionsGetGroupZero()) || !(radius < kMaxRemoteRadius)) {
    return;
  }
  void* buffer = live::meLiveMsgsInstGetDataBuffer(1);
  const uint32_t size = diggablesurfaceNetGrassTo(buffer, x, z, radius, mode, mask, flag);
  live::liveSessionSendMessage(0, 2, 0xFFFFFFFFu, 1, kMsgGrassBrush, 6, 0, buffer, size);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822F6F98, meApplyGrassRemoteBrush);

// meSuppressLongGrassUnderObjects(surface, x, z, radius, lock): the long grass cleared (Clear on long grass and dried
// short grass, mask 10, also sent to the other boxes) under the interact volumes of the objects that keep it off
// (avatar types 18, 24, 27 and 41) within radius of (x, z). Each volume's sphere is placed in the pose the avatar's
// model takes for the current player's pose set; retail reads the pose set at guest address 196 with no current player,
// and native code takes set 0 then.
void meSuppressLongGrassUnderObjects(diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t lock) {
  constexpr uint32_t kClearUnderObjectMask = kGrassMaskLong | kGrassMaskDried;
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(SceneOf(surface)));
  mlVec centre{x, 0.0f, z};
  const int32_t count = scene::sceneObjHitTestStaticSphereVol(hits, &centre, radius, kSurfaceMaskInteract);
  if (count > 0) {
    const app::appScene_s* active = app::appSceneGetActiveScene();
    for (int32_t index = 0; index < count; ++index) {
      avatar::avatarInst_s* avatar = scene::sceneObjHitWorkspaceGetContact(hits, index);
      if (!IsLongGrassFreeObject(avatar::avatarInstGetType(avatar))) {
        continue;
      }
      const model::modelInst_s* model = avatar::avatarInstGetModel(avatar);
      const anim::animPose_s* pose = nullptr;
      if (model != nullptr) {
        // The pose of the active scene's buffer (its poseIndex), the first without an active scene.
        const uint32_t set = active != nullptr ? static_cast<uint32_t>(active->poseIndex) : 0u;
        pose = model::modelInstGetPose(model, set);
        if (pose == nullptr) {
          pose = model::modelInstGetDefaultPose(model, set);
        }
      }
      const avatar::avatarVolumeUnit_s* unit = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, kSurfaceMaskInteract, 0, 0xFFFFFFFFu, 1);
      if (unit == nullptr) {
        continue;
      }
      while (unit != nullptr) {
        const float unitRadius = avatar::avatarVolumeUnitSphereTransform(unit, avatar::avatarInstGetMtx(avatar), pose, &centre);
        meApplyGrassBrush(surface, centre.x, centre.z, unitRadius, kGrassModeClear, kClearUnderObjectMask, lock, 0);
        meApplyGrassRemoteBrush(centre.x, centre.z, unitRadius, kGrassModeClear, kClearUnderObjectMask, 0);
        surface->tagCountCacheInvalid = 1;
        unit = avatar::avatarVolumeFindNextUnit(avatar, unit, kSurfaceMaskInteract, 0xFFFFFFFFu);
      }
      active = app::appSceneGetActiveScene();
    }
  }
  scene::sceneObjHitUnlock(hits);  // inlined by the original
}
DETIP_NATIVE(sub_822F70B0, meSuppressLongGrassUnderObjects);

// diggablesurfaceClearGrassOnGardenEdge(surface) (name proposed): no grass on the four lines of the garden's current
// edge (+- its half width): each cleared in the fin vertex buffer locked around the four.
void diggablesurfaceClearGrassOnGardenEdge(diggablesurfaceInst_s* surface) {
  if (surface == nullptr) {
    return;
  }
  const garden::gardenMain_s* garden = surface->garden;
  if (garden == nullptr) {
    return;
  }
  const float halfWidth = static_cast<float>(garden::gardenMainGetHalfSize(garden));
  surface->fieldsDirty = 1;
  diggablesurfaceFinVertex_s* finData = nullptr;  // what LockVB leaves alone when the buffer is locked already
  diggableSurfaceLockVB(surface, surface->finIndex, &finData);
  const int32_t low = Int(-halfWidth);
  const int32_t high = Int(halfWidth);
  int32_t a;
  int32_t b;
  int32_t c;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, low, low, &c, &a);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, high, low, &b, &a);
  diggablesurfaceClearGrassInBox(surface, c, b, a, a, finData);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, low, high, &c, &a);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, high, high, &b, &a);
  diggablesurfaceClearGrassInBox(surface, c, b, a, a, finData);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, low, low, &a, &c);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, low, high, &a, &b);
  diggablesurfaceClearGrassInBox(surface, a, a, c, b, finData);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, high, low, &a, &c);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, high, high, &a, &b);
  diggablesurfaceClearGrassInBox(surface, a, a, c, b, finData);
  diggableSurfaceUnlockVB(surface, surface->finIndex);
}
DETIP_NATIVE(sub_822F72F8, diggablesurfaceClearGrassOnGardenEdge);

// diggableSurfaceDrawProjectedDecal(surface, eye, target, up, size, a, texture, b, c, d): a decal projected on the
// ground from eye towards target: an orthographic size by size projection (near 0.1, far 30 past the target) through a
// look at view, drawn by diggableSurfaceDrawProjectedDecalImpl. The point where the eye's line meets y = 0 is worked
// out and handed on, but the draw never reads it (a retail leftover). The original's four arguments between texture
// and b are never read and are left out.
void diggableSurfaceDrawProjectedDecal(diggablesurfaceInst_s* surface, const mlVec* eye, const mlVec* target, const mlVec* up, float size, uint32_t a, db::dbTexture_s* texture, uint32_t b, uint32_t c, uint32_t d) {
  constexpr float kDecalNear = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1, 0x8215C720
  constexpr float kDecalDepth = 30.0f;                              // 0x820E74F4
  const mlVec way = *target - *eye;
  ml::mlMtx44 projection;
  ml::mlMtx44 view;
  d3dx::D3DXMatrixOrthoLH(&projection, size, size, kDecalNear, Length(way) + kDecalDepth);
  d3dx::D3DXMatrixLookAtLH(&view, eye, target, up);
  const mlVec ground = *eye - way * (eye->y / way.y);
  diggableSurfaceDrawProjectedDecalImpl(surface, &view, &projection, a, texture, 0, 0, 0, &ground, 0, 0, b, c, d);
}
DETIP_NATIVE(sub_822F4DE0, diggableSurfaceDrawProjectedDecal);

// diggableSurfaceSetWaterAspectConstant(device, gs): the water's aspect correction into pixel shader constant 27 (the
// device's +6448): (1, 0, 0, 0) on a wide screen or below 16:9, a fixed (0.75, 0.175, 0, 0) above it (a static the
// original builds on its first use), nothing at exactly 16:9 (or a NaN aspect).
void diggableSurfaceSetWaterAspectConstant(gpu::D3DDevice* device, const gs::gsState_s* gs) {
  constexpr uint32_t kWaterAspectConstant = 27;
  constexpr double kSixteenByNine = std::bit_cast<double>(0x3FFC71C71C71C71Cull);  // 0x82161748
  constexpr float kTallScale = 0.75f;                                       // 0x8212BF74
  constexpr float kTallOffset = std::bit_cast<float>(0x3E333333u);          // 0.175, 0x8212BF70
  static const float kTallConstant[4] = {kTallScale, kTallOffset, 0.0f, 0.0f};  // 0x83E9CDE8
  const float aspect = gs::gsStateGetAspect(gs);
  if (video::videoMainGetWorkspace()->wideScreen != 0 || static_cast<double>(aspect) < kSixteenByNine) {
    const float wide[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    render::renderDeviceSetPixelShaderConstantF(device, kWaterAspectConstant, wide, 1);
    return;
  }
  if (!(static_cast<double>(aspect) > kSixteenByNine)) {
    return;
  }
  render::renderDeviceSetPixelShaderConstantF(device, kWaterAspectConstant, kTallConstant, 1);
}
DETIP_NATIVE(sub_822F61A8, diggableSurfaceSetWaterAspectConstant);

}  // namespace detip::native::diggablesurface
