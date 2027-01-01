// diggablesurface_inst, native: a diggable surface instance, the garden's ground: the vertex and quad getters, the
// changed boxes, the per frame update (snow by area, the buffer swaps), the drink source grid, the isolated dried
// vertex filter, the moulds stamped into the ground, the questions the rest of the game asks of it, and its three
// serialisers.
//
// Its construction and destruction, the fin, hit and patch buffers, the tessellation factor pass and the field texture
// upload (wave 4) reach the GPU through the render device interface (game/draw/draw_device_pending.h).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/draw/draw_device_pending.h"
#include "game/draw/draw_pending.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/stats/stats.h"
#include "game/cam/cam.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/modding/packets/ground_layer.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "game/weather/weather.h"
#include "ml/ml_interp.h"
#include "ml/ml_isect.h"
#include "ml/ml_rsqrt.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

constexpr float kLastQuad = 127.0f;  // 0x82161738

}  // namespace

// diggablesurfaceInstGetSurfaceTypeAtWorldPosition(surface, pos): the surface type of the vertex nearest pos (clamped
// into the grid), the position's x and z cut to ints first.
uint32_t diggablesurfaceInstGetSurfaceTypeAtWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos) {
  const int32_t z = Int(pos->z);
  const int32_t x = Int(pos->x);
  int32_t vertexX;
  int32_t vertexZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, x, z, &vertexX, &vertexZ);
  return diggablesurfaceInstGetSurfaceTypeAtVertex(surface, vertexX, vertexZ);
}
DETIP_NATIVE(sub_822FDFF8, diggablesurfaceInstGetSurfaceTypeAtWorldPosition);

// diggablesurfaceInstGetSurfaceTypeAtWorldPositionWithExclusions(surface, pos, exclusions): as the plain one, leaving
// out the excluded type.
uint32_t diggablesurfaceInstGetSurfaceTypeAtWorldPositionWithExclusions(const diggablesurfaceInst_s* surface, const mlVec* pos, uint32_t exclusions) {
  const int32_t z = Int(pos->z);
  const int32_t x = Int(pos->x);
  int32_t vertexX;
  int32_t vertexZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, x, z, &vertexX, &vertexZ);
  return diggablesurfaceInstGetSurfaceTypeAtVertexWithExclusions(surface, vertexX, vertexZ, exclusions);
}
DETIP_NATIVE(sub_822FE060, diggablesurfaceInstGetSurfaceTypeAtWorldPositionWithExclusions);

// diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x, z, pos): the world position of a vertex, its height
// kept between -31 and 41.
void diggablesurfaceInstGetWorldPositionFromVertexCoords(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, mlVec* pos) {
  const float half = surface->width * 0.5f;
  *pos = {VertexToWorld(x, surface->width, half), ClampHeight(surface->field.heightField[Vertex(x, z)]), VertexToWorld(z, surface->width, half)};
}
DETIP_NATIVE(sub_822FEE18, diggablesurfaceInstGetWorldPositionFromVertexCoords);

// diggablesurfaceInstGetPositionIsWithin(surface, pos): 1 when pos falls on the grid.
int32_t diggablesurfaceInstGetPositionIsWithin(const diggablesurfaceInst_s* surface, const mlVec* pos) {
  const float perUnit = 1.0f / surface->width;
  const float acrossX = perUnit * pos->x + 0.5f;
  const float acrossZ = pos->z * perUnit + 0.5f;
  const int32_t x = Int(acrossX * kVerticesAcross);
  const int32_t z = Int(acrossZ * kVerticesAcross);
  return x >= 0 && x < kVertices && z >= 0 && z < kVertices ? 1 : 0;
}
DETIP_NATIVE(sub_822FEEC0, diggablesurfaceInstGetPositionIsWithin);

// diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(surface, pos, quadX, quadZ): the grid quad under pos, kept
// within 0 and 127.
void diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos, int32_t* quadX, int32_t* quadZ) {
  const float perUnit = 1.0f / surface->width;
  const float acrossX = pos->x * perUnit + 0.5f;
  const float acrossZ = pos->z * perUnit + 0.5f;
  const int32_t z = Int(acrossZ * kVerticesAcross);
  const int32_t x = Int(acrossX * kVerticesAcross);
  const float clampedX = std::min(std::max(0.0f, static_cast<float>(x)), kLastQuad);
  const float clampedZ = std::min(std::max(0.0f, static_cast<float>(z)), kLastQuad);
  *quadX = Int(clampedX);
  *quadZ = Int(clampedZ);
}
DETIP_NATIVE(sub_822FF0E8, diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition);

// diggableSurfaceSetHeights(surface, fields) (name proposed): the fields copied in (when they are not the surface's
// own), the fin buffers rebuilt and the A* graph updated over the whole surface.
void diggableSurfaceSetHeights(diggablesurfaceInst_s* surface, const diggableSurfaceField_s* fields) {
  if (&surface->field != fields) {
    std::memcpy(&surface->field, fields, sizeof(diggableSurfaceField_s));
    modding::packets::ForgetLayer(surface);  // native only: the mods' packets poured on it are gone
  }
  diggableSurfaceBuildFinBuffers(surface);
  const float half = surface->width * 0.5f;
  mlVec max{half, kBoxTop, half};
  mlVec min{-half, kBoxBottom, -half};
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, 1, 1);
}
DETIP_NATIVE(sub_822FD1F0, diggableSurfaceSetHeights);

// diggableSurfaceSwapBuffers(surface) (name proposed): with an upload pending for the other pair and the pair drawn
// now not the one it went to, the pair drawn now locked and the pending rectangle copied into it, the copy marked done;
// then the pair drawn flips (0 and 1).
void diggableSurfaceSwapBuffers(diggablesurfaceInst_s* surface) {
  const uint32_t buffer = surface->fieldTexturePair;
  const int32_t next = static_cast<int32_t>(buffer + 1u) % 2;
  if (surface->pendingCopy != 0 && surface->pendingPair != buffer) {
    diggablesurfaceLockedPair_s locked;
    diggableSurfaceLockBufferSurfaces(surface, buffer, &locked);
    const uint32_t bits[2] = {locked.bitsA, locked.bitsB};
    diggableSurfaceCopyUploadedRect(surface, bits, surface->pendingBits);
    const uint32_t now = surface->fieldTexturePair;
    surface->pendingCopy = 0;
    surface->pendingPair = now;
    surface->pendingBits[0] = bits[0];
    surface->pendingBits[1] = bits[1];
  }
  surface->fieldTexturePair = static_cast<uint32_t>(next);
}
DETIP_NATIVE(sub_822FFFD8, diggableSurfaceSwapBuffers);

// diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, x, z, outX, outZ): the vertex under the whole
// world coordinates x and z (each over the width, plus a half, times 128, toward zero), clamped to the surface.
void diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, int32_t* outX, int32_t* outZ) {
  const float vx = (static_cast<float>(x) / surface->width + 0.5f) * kVerticesAcross;
  *outX = Int(vx);
  const float vz = (static_cast<float>(z) / surface->width + 0.5f) * kVerticesAcross;
  *outZ = Int(vz);
  *outX = ClampVertex(*outX);
  *outZ = ClampVertex(*outZ);
}
DETIP_NATIVE(sub_822FF018, diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition);

// diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1): the changed fin vertex box grown to hold the given one
// (or set to it when there is none).
void diggablesurfaceInstClampVertexCoords(diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1) {
  diggablesurfaceRect_s& box = surface->vertexBox;
  if (surface->vertexBoxSet == 0) {
    box = {x0, z0, x1, z1};
    surface->vertexBoxSet = 1;
    return;
  }
  box.minX = std::min(x0, box.minX);
  box.minZ = std::min(z0, box.minZ);
  box.maxX = std::max(x1, box.maxX);
  box.maxZ = std::max(z1, box.maxZ);
  surface->vertexBoxSet = 1;
}
DETIP_NATIVE(sub_822FF448, diggablesurfaceInstClampVertexCoords);

// diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(surface, x0, z0, x1, z1): the attribute texture's dirty
// rectangle grown to hold the given one (or set to it when there is none).
void diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1) {
  diggablesurfaceRect_s& rect = surface->dirtyRect;
  if (surface->dirtyRectSet == 0) {
    rect.minX = x0;
    surface->dirtyRectSet = 1;
    rect.minZ = z0;
    rect.maxX = x1;
    rect.maxZ = z1;
    return;
  }
  rect.minX = std::min(rect.minX, x0);
  rect.minZ = std::min(rect.minZ, z0);
  rect.maxX = std::max(rect.maxX, x1);
  rect.maxZ = std::max(rect.maxZ, z1);
}
DETIP_NATIVE(sub_822FF520, diggablesurfaceInstUpdateAttributeTextureDirtyRectangle);

namespace {

constexpr float kSnowAreaCellsAcross = 8.0f;                           // 0x82152408
constexpr float kSnowyShare = std::bit_cast<float>(0x3F333333u);       // 0.7, 0x8204E438
constexpr float kFilterLow = 1.0f;                                     // 0x8215C734
constexpr float kFilterHigh = 127.0f;                                  // 0x82161738
constexpr float kSnowChange = std::bit_cast<float>(0x38D1B717u);       // 0.0001, 0x82161404
constexpr float kSnowBlendHours = std::bit_cast<float>(0x3D4CCCCDu);   // 0.05, 0x820CC434
constexpr float kRainBlendDays = std::bit_cast<float>(0x3B088889u);    // 0.05 / 24, 0x82161174
constexpr float kDrinkCell = 16.0f;                                    // 0x8200843C
constexpr float kDrinkCellCentre = 8.0f;                               // 0x82152408
constexpr uint32_t kDrinkSourceType = 9;                               // scenePinataFoodSource_Type_Drink
constexpr uint32_t kFoodSourceActive = 0x00200000;
constexpr uint8_t kDriedTint[3] = {0xA7, 0x91, 0x4B};

// The mould's hit layers (dbMoldGeometryDoXZHitTest's types): what a layer sets at a vertex.
enum MoldLayer : int32_t {
  kMoldGrass = 1,
  kMoldLongGrass = 2,
  kMoldSand = 3,
  kMoldSnow = 4,
};

// The layers dbMoldGeometryDoXZHitTest is asked for at most.
constexpr uint32_t kMoldMaxHits = 3;

// The grass at a vertex set by a mould, keeping the grass and dried grass counts.
void SetMoldGrass(diggablesurfaceInst_s* surface, uint32_t vertex, float value) {
  diggableSurfaceField_s& field = surface->field;
  const float grass = field.grassLengthField[vertex];
  if (!(value <= 0.0f) && grass == 0.0f) {
    ++surface->numVerticesWithGrass;
    if (!(field.driedGroundField[vertex] <= 0.0f)) {
      ++surface->numVerticesWithDriedGrass;
    }
  } else if (value == 0.0f && !(field.grassLengthField[vertex] <= 0.0f)) {
    --surface->numVerticesWithGrass;
    if (!(field.driedGroundField[vertex] <= 0.0f)) {
      --surface->numVerticesWithDriedGrass;
    }
  }
  field.grassLengthField[vertex] = value;
}

// Sand or snow laid by a mould: the grass (and its counts) and the other cover cleared, the dried ground cleared, the
// cover set. Nothing for a value of 0 or less (a NaN goes ahead, as the original's branches have it).
void SetMoldCover(diggablesurfaceInst_s* surface, uint32_t vertex, float value, float* cover, float* other) {
  if (value <= 0.0f) {
    return;
  }
  diggableSurfaceField_s& field = surface->field;
  if (!(field.grassLengthField[vertex] <= 0.0f)) {
    field.grassLengthField[vertex] = 0.0f;
    --surface->numVerticesWithGrass;
    if (!(field.driedGroundField[vertex] <= 0.0f)) {
      --surface->numVerticesWithDriedGrass;
    }
  }
  other[vertex] = std::min(0.0f, other[vertex]);
  field.driedGroundField[vertex] = 0.0f;
  cover[vertex] = value;
}

}  // namespace

// meGetTaperedSurfaceValue(x, z, width, low, high): per axis, 0 outside [low, high], within 10 vertices of an end the
// distance to it over width, 1 further in; the product of the two axes.
float meGetTaperedSurfaceValue(uint32_t x, uint32_t z, uint32_t width, uint32_t low, uint32_t high) {
  float alongX = 1.0f;
  if (x < low || x > high) {
    alongX = 0.0f;
  } else if (x - low <= 10) {
    alongX = static_cast<float>(x - low) / static_cast<float>(width);
  } else if (high - x <= 10) {
    alongX = static_cast<float>(high - x) / static_cast<float>(width);
  }
  if (z < low || z > high) {
    return 0.0f;
  }
  if (z - low <= 10) {
    return (static_cast<float>(z - low) / static_cast<float>(width)) * alongX;
  }
  if (high - z <= 10) {
    return (static_cast<float>(high - z) / static_cast<float>(width)) * alongX;
  }
  return alongX;
}
DETIP_NATIVE(sub_822FB9C0, meGetTaperedSurfaceValue);

// diggablesurfaceInstAfterAstarInit(surface): once the scene's A* graph exists, a disabled drink source on the centre
// of every 16 unit cell of the surface (width / 16 per side, for the water to enable), then the A* graph updated over
// the whole surface (the inlined diggablesurfaceAStarUpdateEntire: the box between the world positions of vertices
// (0, 0) and (128, 128)).
void diggablesurfaceInstAfterAstarInit(diggablesurfaceInst_s* surface) {
  mlVec pos{0.0f, 0.0f, 0.0f};
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(SceneOf(surface));
  const uint32_t cells = static_cast<uint32_t>(surface->maxNumAstarUnitsPerSide);
  surface->drinkSources = static_cast<Ptr<scene::scenePinataFoodSource_s>*>(gl::glMemAlloc(cells * cells * static_cast<uint32_t>(sizeof(Ptr<scene::scenePinataFoodSource_s>))));
  uint32_t index = 0;
  for (int32_t row = 0; row < surface->maxNumAstarUnitsPerSide; ++row) {
    pos.z = (static_cast<float>(row) - static_cast<float>(surface->maxNumAstarUnitsPerSide) * 0.5f) * kDrinkCell + kDrinkCellCentre;
    for (int32_t column = 0; column < surface->maxNumAstarUnitsPerSide; ++column) {
      const int32_t count = surface->maxNumAstarUnitsPerSide;
      scene::scenePinataFoodSourceWorkspace_s* workspace = scene::scenePinataGetFoodSources(app::appSceneGetPinata(SceneOf(surface)));
      pos.x = (static_cast<float>(column) - static_cast<float>(count) * 0.5f) * kDrinkCell + kDrinkCellCentre;
      surface->drinkSources[index] = scene::scenePinataFoodSourceInsert(workspace, background, background, &pos, kDrinkSourceType, 0);
      scene::scenePinataFoodSource_s* source = surface->drinkSources[index];
      const scene::scenePinataFoodSourceWorkspace_s* manager = scene::scenePinataFoodSourceGetManager(source);
      const uint32_t flags = *scene::scenePinataFoodSourceGetFlags(source) & ~kFoodSourceActive;
      scene::scenePartitionCube_s* partition = app::appSceneGetPartitionCube(scene::scenePinataFoodSourceWorkspaceGetScene(manager));
      *scene::scenePinataFoodSourceGetFlags(source) = flags;
      scene::_scenePartitionCubeRemoveOccupancy(partition, scene::scenePinataFoodSourceGetPartition(source), scene::scenePinataFoodSourceGetOccupancyA(source), scene::scenePinataFoodSourceGetOccupancyB(source));
      ++index;
    }
  }
  const float half = surface->width * 0.5f;
  const mlVec min{-half, ClampHeight(surface->field.heightField[0]), -half};
  const mlVec max{half, ClampHeight(surface->field.heightField[kGridVertices - 1]), half};
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, 1, 1);
}
DETIP_NATIVE(sub_822FBAF8, diggablesurfaceInstAfterAstarInit);

// diggableSurfaceUpdateSnowAreaField(surface) (name proposed): with rain to snow on and the snow area dirty, the 8 by 8
// snow area field rebuilt: a cell is snowy (1) when the mean of the snow field over its vertices is above 0.7.
void diggableSurfaceUpdateSnowAreaField(diggablesurfaceInst_s* surface) {
  if (surface->rainToSnowEnable == 0 || surface->snowAreaFieldDirty == 0) {
    return;
  }
  const float width = surface->width;
  const float vertexSpacing = width * kOneOverGridVertices;
  const float cellWidth = width * 0.125f;
  surface->snowAreaFieldDirty = 0;
  const float perVertex = 1.0f / vertexSpacing;
  const auto cellEdge = [&](int32_t cell) {
    return Int(static_cast<float>(cell) * cellWidth * perVertex + 0.5f);
  };
  for (int32_t cellZ = 0; cellZ < 8; ++cellZ) {
    const int32_t zStart = cellEdge(cellZ);
    const int32_t zEnd = cellEdge(cellZ + 1);
    const int32_t zCount = zEnd - zStart;
    for (int32_t cellX = 0; cellX < 8; ++cellX) {
      float sum = 0.0f;
      const int32_t xStart = cellEdge(cellX);
      const int32_t xEnd = cellEdge(cellX + 1);
      const int32_t vertices = (xEnd - xStart) * zCount;
      for (int32_t z = zStart; z < zEnd; ++z) {
        for (int32_t x = xStart; x < xEnd; ++x) {
          sum += surface->field.snowField[Vertex(x, z)];
        }
      }
      surface->field.snowAreaField[cellX * 8 + cellZ] = sum / static_cast<float>(vertices) > kSnowyShare ? 1u : 0u;
    }
  }
}
DETIP_NATIVE(sub_822FC0D8, diggableSurfaceUpdateSnowAreaField);

// diggableSurfaceGetSnowAreaAtPosition(surface, pos) (name proposed): how snowy the garden is at pos, 0 to 1: the snow
// area field bilinearly between the centres of the cell under pos and its neighbours on pos's side (the cell itself at
// the edges). 0 off the surface. (The guest C runtime's floor is exact, as the host's.)
float diggableSurfaceGetSnowAreaAtPosition(const diggablesurfaceInst_s* surface, const mlVec* pos) {
  const float width = surface->width;
  const float half = width * 0.5f;
  if (std::fabs(pos->x) > half || std::fabs(pos->z) > half) {
    return 0.0f;
  }
  const float cell = width * 0.125f;
  const float halfCell = cell * 0.5f;
  const float perUnit = 1.0f / width;
  const float perCell = 1.0f / cell;
  const float fromLeft = half + pos->x;
  const float fromNear = half + pos->z;
  const int32_t cellX = Int((perUnit * fromLeft) * kSnowAreaCellsAcross);
  const int32_t cellZ = Int((perUnit * fromNear) * kSnowAreaCellsAcross);
  const float floorX = std::floor(perCell * fromLeft);
  const float floorZ = std::floor(perCell * fromNear);
  const float intoX = fromLeft - floorX * cell;
  const float intoZ = fromNear - floorZ * cell;
  const int32_t stepX = intoX < halfCell ? -1 : 1;
  const int32_t stepZ = intoZ < halfCell ? -1 : 1;
  const float centreX = halfCell + static_cast<float>(cellX) * cell;
  const float centreZ = halfCell + static_cast<float>(cellZ) * cell;
  const int32_t nextX = cellX + stepX < 0 || cellX + stepX >= 8 ? cellX : cellX + stepX;
  const int32_t nextZ = cellZ + stepZ < 0 || cellZ + stepZ >= 8 ? cellZ : cellZ + stepZ;
  const float nextCentreX = halfCell + static_cast<float>(nextX) * cell;
  const float nextCentreZ = halfCell + static_cast<float>(nextZ) * cell;
  const float tx = nextX == cellX ? 0.0f : (fromLeft - centreX) / (nextCentreX - centreX);
  const float tz = nextZ == cellZ ? 0.0f : (fromNear - centreZ) / (nextCentreZ - centreZ);
  const auto snowy = [&](int32_t cx, int32_t cz) {
    return surface->field.snowAreaField[cx * 8 + cz] != 0 ? 1.0f : 0.0f;
  };
  const float here = snowy(cellX, cellZ);
  const float acrossX = snowy(nextX, cellZ);
  const float acrossZ = snowy(cellX, nextZ);
  const float diagonal = snowy(nextX, nextZ);
  return ml::Lerp(ml::Lerp(here, acrossX, tx), ml::Lerp(acrossZ, diagonal, tx), tz);
}
DETIP_NATIVE(sub_822FC328, diggableSurfaceGetSnowAreaAtPosition);

// diggableSurfaceUpdate(surface): once, the environment cube map generated at the origin. With rain to snow on and the
// garden the active scene: while it rains, the rain at the camera turns to snow by the snow area (the snow render level
// set to the snowy share of the rain, the rain render level to the rest, over 0.05 hours) whenever that share moves;
// without rain the weather follows its own blends and the share resets. Then the dried tint, the net tick, the dirty
// field rectangle uploaded, the fin buffers and the field texture pairs swapped, the dirty flag cleared, the tag counts
// and the snow area field brought up to date. The original tests the address of the weather's rain blends for null,
// which an address inside the scene never is.
void diggableSurfaceUpdate(diggablesurfaceInst_s* surface) {
  static constexpr mlVec kOrigin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin
  if (surface->haveGeneratedEnvCubemap == 0) {
    surface->haveGeneratedEnvCubemap = 1;
    render::drawCommonResetStateNoBlock(render::renderGetDevice());
    support::supportGenCubeMapGenerate(SceneOf(surface), &kOrigin);
  }
  if (surface->rainToSnowEnable != 0) {
    app::appScene_s* scene = SceneOf(surface);
    weather::weatherObject_s* weatherObject = app::appSceneGetWeather(scene);
    const float rain = weatherObject->precipitationLevel.value;
    if (scene == app::appSceneGetActiveScene()) {
      if (!(rain > kSnowChange)) {
        weatherObject->precipitationInstant = 0;
        surface->lastSnowIntensity = 0.0f;
      } else {
        mlVec camera;
        cam::camMainGetPos(&camera);
        const float snowArea = diggableSurfaceGetSnowAreaAtPosition(surface, &camera);
        const float snow = snowArea * rain;
        if (std::fabs(snow - surface->lastSnowIntensity) > kSnowChange) {
          weatherObject->precipitationInstant = 1;
          weather::weatherSetSnowRenderLevel(weatherObject, snow, kSnowBlendHours);
          ml::mlFloatBlend_s* blend = &weatherObject->precipitationRenderLevel;
          const float rest = rain - snow;
          const float kept = ml::mlInterpKeepInRange(blend, rest);
          blend->from = blend->value;
          blend->to = kept;
          blend->elapsedTime = 0.0f;
          blend->blendTime = kRainBlendDays;
          surface->lastSnowIntensity = snow;
        }
      }
    }
  }
  surface->driedTint[0] = kDriedTint[0];
  surface->driedTint[1] = kDriedTint[1];
  surface->driedTint[2] = kDriedTint[2];
  diggablesurfaceNetTick(surface);
  diggableSurfaceUploadFields(surface, 0, 1, surface->fieldsDirty, 0, surface->fieldTexturePair);
  diggableSurfaceSwapFinBuffers(surface);
  diggableSurfaceSwapBuffers(surface);
  surface->fieldsDirty = 0;
  meTickTagCountCache(surface);
  diggableSurfaceUpdateSnowAreaField(surface);
}
DETIP_NATIVE(sub_822FC5F0, diggableSurfaceUpdate);

// diggablesurfaceInstFilterBox(surface, minX, minZ, maxX, maxZ): over the box (kept within 1 and 127; x up to maxX
// exclusive, z to maxZ inclusive), a vertex with dried ground whose four neighbours all have dried ground below 0 loses
// its dried ground (and the dried grass count drops when it has grass).
void diggablesurfaceInstFilterBox(diggablesurfaceInst_s* surface, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ) {
  const auto clamp = [](int32_t value) {
    return Int(std::min(std::max(kFilterLow, static_cast<float>(value)), kFilterHigh));
  };
  const int32_t z0 = clamp(minZ);
  const int32_t z1 = clamp(maxZ);
  const int32_t x0 = clamp(minX);
  const int32_t x1 = clamp(maxX);
  float* dried = surface->field.driedGroundField;
  for (int32_t z = z0; z <= z1; ++z) {
    for (int32_t x = x0; x < x1; ++x) {
      const uint32_t vertex = Vertex(x, z);
      if (dried[vertex] <= 0.0f) {
        continue;
      }
      if (!(dried[vertex - kVertices] < 0.0f) || !(dried[vertex + kVertices] < 0.0f)) {
        continue;
      }
      if (!(dried[vertex - 1] < 0.0f) || !(dried[vertex + 1] < 0.0f)) {
        continue;
      }
      dried[vertex] = 0.0f;
      if (!(surface->field.grassLengthField[vertex] <= 0.0f)) {
        --surface->numVerticesWithDriedGrass;
      }
    }
  }
}
DETIP_NATIVE(sub_822FC7D8, diggablesurfaceInstFilterBox);

// diggablesurfaceInstApplyMoldGeometry(surface, mold, matrix, avatar, additive): a mould (the shape a house block, a
// marker or a dug hole presses into the ground) stamped at matrix. Over the vertex box around the mould's transformed
// bounds, each vertex the mould covers takes the mould's height (added to the ground when additive), loses its long
// grass and gets the mould's layers (grass, long grass, sand, snow); the fin vertices follow. The changed box is
// marked for the fins, the field upload and the hit vertices, the A* graph updated over it, and the scene told. The
// avatar's mould is sent to the session first when it is in the active scene and this box hosts or plays alone.
void diggablesurfaceInstApplyMoldGeometry(diggablesurfaceInst_s* surface, const db::dbMoldGeometry_s* mold, const ml::mlMtx44* matrix, avatar::avatarInst_s* avatar, uint32_t additive) {
  diggablesurfaceFinVertex_s* finData = nullptr;  // left null when the fin buffer is already locked
  if (IsHostingOrAlone(live::liveSessionsGetGroupZero()) && avatar != nullptr && app::appSceneGetActiveScene() == avatar::avatarInstGetScene(avatar)) {
    diggablesurfaceNetSendMold(avatar, additive);
  }

  // The box around the mould's two bound points, moved by the matrix.
  const mlVec boundA = TransformPoint(*db::dbMoldGeometryGetBoundA(mold), *matrix);
  const mlVec boundB = TransformPoint(*db::dbMoldGeometryGetBoundB(mold), *matrix);
  const mlVec centre = (boundA + boundB) * 0.5f;
  const float radius = Distance(boundA, boundB) * 0.5f;
  const float minX = centre.x - radius;
  const float minZ = centre.z - radius;
  const float maxX = centre.x + radius;
  const float maxZ = centre.z + radius;

  // The vertex box, one vertex wider on each side, kept on the grid.
  int32_t lowX;
  int32_t lowZ;
  int32_t highX;
  int32_t highZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(minX), Int(minZ), &lowX, &lowZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(maxX), Int(maxZ), &highX, &highZ);
  const int32_t x0 = ClampVertex(lowX - 1);
  const int32_t z0 = ClampVertex(lowZ - 1);
  const int32_t x1 = ClampVertex(highX + 1);
  const int32_t z1 = ClampVertex(highZ + 1);
  diggableSurfaceLockVB(surface, surface->finIndex, &finData);
  const modding::packets::FieldWrite write(surface, {x0, z0, x1, z1});  // native only: whose ground the mould leaves

  diggableSurfaceField_s& field = surface->field;
  for (int32_t x = x0; x <= x1; ++x) {
    for (int32_t z = z0; z <= z1; ++z) {
      const float half = surface->width * 0.5f;
      const float worldX = VertexToWorld(x, surface->width, half);
      const float worldZ = VertexToWorld(z, surface->width, half);
      float heights[kMoldMaxHits];
      int32_t types[kMoldMaxHits];
      float values[kMoldMaxHits];
      const int32_t hits = db::dbMoldGeometryDoXZHitTest(mold, worldX, worldZ, matrix, kMoldMaxHits, heights, types, values);
      if (hits == 0) {
        continue;
      }
      const uint32_t vertex = Vertex(x, z);
      diggablesurfaceFinVertex_s* fin = FinVertex(finData, x, z);
      mlVec& hit = surface->hitGridVertices[CrossVertex(x, z)];
      const float moldHeight = heights[0];  // the first triangle hit, in the mould's order
      if (additive != 0) {
        field.heightField[vertex] += moldHeight;
        hit.y += moldHeight;
      } else {
        field.heightField[vertex] = moldHeight;
        hit.y = moldHeight;
      }
      field.longGrassLengthField[vertex] = 0.0f;
      if (fin != nullptr) {
        fin->longGrass = 0;
      }
      for (int32_t k = 0; k < hits; ++k) {
        const float value = values[k];
        switch (types[k]) {
          case kMoldGrass:
            SetMoldGrass(surface, vertex, value);
            break;
          case kMoldLongGrass:
            field.longGrassLengthField[vertex] = value;
            if (fin != nullptr) {
              fin->position = {worldX, ClampHeight(field.heightField[vertex]), worldZ};
              fin->longGrass = FieldByte(value);
            }
            break;
          case kMoldSand:
            SetMoldCover(surface, vertex, value, field.sandField, field.snowField);
            break;
          case kMoldSnow:
            SetMoldCover(surface, vertex, value, field.snowField, field.sandField);
            break;
          default:
            break;
        }
      }
      if (fin != nullptr) {
        fin->dried = FieldByte(field.driedGroundField[vertex]);
      }
    }
  }

  diggableSurfaceUnlockVB(surface, surface->finIndex);  // inlined by the original
  diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1);
  diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(surface, x0, z0, x1, z1);
  diggablesurfaceHitsUpdateHalfResolutionHitVertices(surface, x0, z0, x1, z1);
  const mlVec boxMin{minX, kBoxBottom, minZ};
  const mlVec boxMax{maxX, kBoxTop, maxZ};
  diggablesurfaceAStarUpdateXZBox(surface, &boxMin, &boxMax, 1, 1);
  app::appScene_s* scene = SceneOf(surface);
  surface->fieldsDirty = 1;
  support::supportPinataMsg_Send_DiggableSurface_Modified(scene, x0, z0, x1, z1);
}
DETIP_NATIVE(sub_822FC980, diggablesurfaceInstApplyMoldGeometry);

namespace {

constexpr float kPerGridVertex = std::bit_cast<float>(0x387C0BE0u);    // 0x821611FC, 1 / 16641
constexpr float kDrinkSearch = 8.0f;                                   // 0x82152408: the half side searched round a node
constexpr float kNoHeightYet = 1000.0f;                                // 0x82161168
constexpr float kSameHeight = std::bit_cast<float>(0x3A83126Fu);       // 0x8204A4A0, 0.001
constexpr float kDrinkCellsPerUnit = 0.0625f;                          // 0x821611C8, 1 / 16
constexpr float kPack = 511.0f;                                        // 0x821614A8
constexpr float kPackNegative = -511.0f;                               // 0x821614AC
constexpr float kProbe = 0.5f;                                         // 0x820CC70C: above and below the point
constexpr float kMudDepth = -4.0f;                                     // 0x821611B8: a vertex deeper than this wets
constexpr float kMudPerWetVertex = std::bit_cast<float>(0x3D23D70Au);  // 0x821613B4, 0.04
constexpr float kMudScale = 5.0f;                                      // 0x820E6E90

// The tie breaker of diggablesurfaceInstGetHighestCoverageSurfaceXZBox (0x820E850C), per surface tag from soil: the
// smaller wins a tie.
constexpr uint32_t kHighestCoveragePriority[kSurfaceTags] = {9, 11, 12, 7, 8, 6, 0, 0, 1, 2, 4, 3, 5, 10};

constexpr int32_t kNoClass = 46;        // supportPinataTagClassify of a tag in no class
constexpr uint32_t kFloorMask = 8;      // SurfaceMask_Floor, for the height probe
constexpr int32_t kMudReach = 4;        // vertices each way that wet a vertex
constexpr int32_t kDrinkCheckHalf = 24;  // the rectangle diggablesurfaceInstGetNumVerticesInRectangleOfTypes counts

// fctiwz of the float of an int: an int through a float and back, as the rectangle count does with its corners.
int32_t ThroughFloat(int32_t value) {
  return Int(static_cast<float>(value));
}

int32_t Absolute(int32_t value) {
  return value >= 0 ? value : static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

// The component packing of the compressed NBT: x * 511 less ((z * -511) << 10 plus y * -511) << 10, by 32 bit words.
uint32_t Pack(const mlVec& v) {
  const uint32_t x = static_cast<uint32_t>(Int(v.x * kPack));
  const uint32_t y = static_cast<uint32_t>(Int(v.y * kPackNegative));
  const uint32_t z = static_cast<uint32_t>(Int(v.z * kPackNegative));
  return x - (((z << 10) + y) << 10);
}

}  // namespace

// diggablesurfaceInstGetCoverageStats(surface, longGrass, grass, water, soil, hardSoil, snow, sand, outside): the share
// of the whole grid (16641 vertices) each surface group covers, from the tag count cache: long grass, grass, water
// (shallow and deep), soil (soil, mud, slabs, gravel, boundary, exterior and plants), hard soil, snow and sand; outside
// is 1 less the share of vertices inside the garden's half width.
void diggablesurfaceInstGetCoverageStats(const diggablesurfaceInst_s* surface, float* longGrass, float* grass, float* water, float* soil, float* hardSoil, float* snow, float* sand, float* outside) {
  *longGrass = 0.0f;
  *grass = 0.0f;
  const garden::gardenMain_s* garden = surface->garden;
  *water = 0.0f;
  *soil = 0.0f;
  *hardSoil = 0.0f;
  *snow = 0.0f;
  *sand = 0.0f;
  *outside = 0.0f;
  const float halfWidth = static_cast<float>(garden::gardenMainGetHalfSize(garden));
  const int32_t low = fpu::ConvertToInt32TowardZero(-static_cast<double>(halfWidth));
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, low, low, &x0, &z0);
  const int32_t high = Int(halfWidth);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, high, high, &x1, &z1);
  // The groups by tag from soil, as the original's jump table sorts them.
  float* const groups[kSurfaceTags] = {soil, sand, snow, grass, soil, longGrass, soil, soil, soil, soil, water, water, soil, hardSoil};
  for (uint32_t tag = 0; tag < kSurfaceTags; ++tag) {
    const int32_t count = static_cast<int32_t>(surface->tagCounts[tag]);
    float* const group = groups[tag];
    *group += static_cast<float>(count);
  }
  const int32_t acrossX = x1 - x0 + 1;
  const int32_t acrossZ = z1 - z0 + 1;
  const int32_t inside = static_cast<int32_t>(static_cast<uint32_t>(acrossX) * static_cast<uint32_t>(acrossZ));
  *outside = 1.0f - static_cast<float>(inside) * kPerGridVertex;
  *longGrass *= kPerGridVertex;
  *grass *= kPerGridVertex;
  *water *= kPerGridVertex;
  *soil *= kPerGridVertex;
  *hardSoil *= kPerGridVertex;
  *snow *= kPerGridVertex;
  *sand *= kPerGridVertex;
}
DETIP_NATIVE(sub_822FDD00, diggablesurfaceInstGetCoverageStats);

// diggablesurfaceInstGetSurfaceTypeAtVertex(surface, x, z): the surface tag of a vertex (SurfaceTypeAtVertex).
uint32_t diggablesurfaceInstGetSurfaceTypeAtVertex(const diggablesurfaceInst_s* surface, int32_t x, int32_t z) {
  return SurfaceTypeAtVertex(surface, Vertex(x, z));
}
DETIP_NATIVE(sub_822FE0D8, diggablesurfaceInstGetSurfaceTypeAtVertex);

// diggablesurfaceInstGetSurfaceTypeAtVertexWithExclusions(surface, x, z, excluded): as the plain one, a test that would
// give the excluded tag falling through to the next. Excluding deep water gives shallow water; hard soil cannot be
// excluded; excluding mud gives soil.
uint32_t diggablesurfaceInstGetSurfaceTypeAtVertexWithExclusions(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, uint32_t excluded) {
  const diggableSurfaceField_s& field = surface->field;
  const uint32_t vertex = Vertex(x, z);
  const float height = field.heightField[vertex];
  if (!(height > kWaterHeight)) {
    if (!(height > kDeepWaterHeight) && excluded != kSurfaceDeepWater) {
      return kSurfaceDeepWater;
    }
    if (excluded != kSurfaceShallowWater) {
      return kSurfaceShallowWater;
    }
  }
  if (field.plantField[vertex] != 0 && excluded != kSurfacePlants) {
    return kSurfacePlants;
  }
  if (field.longGrassLengthField[vertex] > 0.0f && excluded != kSurfaceLongGrass) {
    return kSurfaceLongGrass;
  }
  if (field.snowField[vertex] > 0.0f && excluded != kSurfaceSnow) {
    return kSurfaceSnow;
  }
  if (field.sandField[vertex] > 0.0f && excluded != kSurfaceSand) {
    return kSurfaceSand;
  }
  if (field.grassLengthField[vertex] > 0.0f && field.driedGroundField[vertex] == 0.0f && excluded != kSurfaceGrass) {
    return kSurfaceGrass;
  }
  if (field.driedGroundField[vertex] > 0.0f) {
    return kSurfaceHardSoil;
  }
  if (field.mudField[vertex] > kMudThreshold && excluded != kSurfaceMud) {
    return kSurfaceMud;
  }
  return kSurfaceSoil;
}
DETIP_NATIVE(sub_822FE238, diggablesurfaceInstGetSurfaceTypeAtVertexWithExclusions);

// diggablesurfaceInstGetHighestCoverageSurfaceXZBox(surface, min, max): the surface tag most vertices of the box have
// (by world x and z, clamped onto the grid); a tie goes to the tag of the smaller priority (slabs and gravel first,
// then boundary, exterior, deep water, shallow water, plants, long grass, grass, mud, soil, hard soil, sand, snow). An
// empty box gives soil. The counts are indexed by the tag's place in its class; every tag a vertex can have is a
// surface tag, so the index stays within the 14.
uint32_t diggablesurfaceInstGetHighestCoverageSurfaceXZBox(const diggablesurfaceInst_s* surface, const mlVec* min, const mlVec* max) {
  uint32_t counts[kSurfaceTags] = {};
  const int32_t minX = Int(min->x);
  const int32_t minZ = Int(min->z);
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, minX, minZ, &x0, &z0);
  const int32_t maxZ = Int(max->z);
  const int32_t maxX = Int(max->x);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, maxX, maxZ, &x1, &z1);
  for (int32_t x = x0; x <= x1; ++x) {
    for (int32_t z = z0; z <= z1; ++z) {
      const uint32_t tag = diggablesurfaceInstGetSurfaceTypeAtVertex(surface, x, z);
      const int32_t tagClass = support::supportPinataTagClassify(static_cast<int32_t>(tag));
      const uint32_t classFirst = tagClass == kNoClass ? 1u : static_cast<uint32_t>(support::supportPinataTagClassFirstTag(tagClass));
      ++counts[(tag - classFirst + 0xFFFFu) & 0xFFFFu];
    }
  }
  uint32_t best = 0;
  for (uint32_t tag = 1; tag < kSurfaceTags; ++tag) {
    const uint32_t bestCount = counts[best];
    const uint32_t count = counts[tag];
    if (count > bestCount || (count != 0 && count == bestCount && kHighestCoveragePriority[tag] < kHighestCoveragePriority[best])) {
      best = tag;
    }
  }
  return best + kSurfaceSoil;
}
DETIP_NATIVE(sub_822FE3D8, diggablesurfaceInstGetHighestCoverageSurfaceXZBox);

// diggablesurfaceInstGetIsAnyOfRadiusOfType(surface, pos, radius, tag): 1 when a vertex within radius of pos (in x and
// z) has the surface tag, else 0.
int32_t diggablesurfaceInstGetIsAnyOfRadiusOfType(const diggablesurfaceInst_s* surface, const mlVec* pos, float radius, uint32_t tag) {
  const float posX = pos->x;
  const float posZ = pos->z;
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(posX - radius), Int(posZ - radius), &x0, &z0);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(posX + radius), Int(posZ + radius), &x1, &z1);
  for (int32_t x = x0; x <= x1; ++x) {
    const float spacing = surface->width;
    const float halfSpacing = spacing * 0.5f;
    const float awayX = posX - VertexToWorld(x, spacing, halfSpacing);
    const float awayXSquared = awayX * awayX;
    for (int32_t z = z0; z <= z1; ++z) {
      const float awayZ = posZ - VertexToWorld(z, spacing, halfSpacing);
      const float distance = std::sqrt(awayXSquared + awayZ * awayZ);
      if (radius < distance) {
        continue;
      }
      if (SurfaceTypeAtVertex(surface, Vertex(x, z)) == tag) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_822FE578, diggablesurfaceInstGetIsAnyOfRadiusOfType);

// diggablesurfaceInstGetNumVerticesInRectangleOfTypes(surface, pos, halfX, halfZ, tagA, tagB, total): the vertices of
// the rectangle halfX and halfZ (world units) each way round pos that are water (height at or below -2.95; retail
// ignores the two tags, which its one caller passes as deep and shallow water). total, when given, gets every vertex
// of the rectangle.
int32_t diggablesurfaceInstGetNumVerticesInRectangleOfTypes(const diggablesurfaceInst_s* surface, const mlVec* pos, int32_t halfX, int32_t halfZ, uint32_t tagA, uint32_t tagB, uint32_t* total) {
  const float posX = pos->x;
  const float posZ = pos->z;
  const float sideX = static_cast<float>(halfX);
  const float sideZ = static_cast<float>(halfZ);
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, ThroughFloat(Int(posX - sideX)), ThroughFloat(Int(posZ - sideZ)), &x0, &z0);
  const int32_t highZ = Int(sideZ + posZ);
  const int32_t highX = Int(sideX + posX);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, ThroughFloat(highX), ThroughFloat(highZ), &x1, &z1);
  int32_t count = 0;
  if (total != nullptr) {
    *total = 0;
  }
  for (int32_t x = x0; x <= x1; ++x) {
    for (int32_t z = z0; z <= z1; ++z) {
      if (!(surface->field.heightField[Vertex(x, z)] > kWaterHeight)) {
        ++count;
      }
      if (total != nullptr) {
        ++*total;
      }
    }
  }
  return count;
}
DETIP_NATIVE(sub_822FE880, diggablesurfaceInstGetNumVerticesInRectangleOfTypes);

// diggablesurfaceInstGetValidDrinkableWaterPosAtAstarNodePos(surface, out, nodePos): out set to the best water vertex
// (height at or below -2.95) of the square 8 world units each way round the node: the lowest (its height kept between
// -31 and 41), and among heights within 0.001 of the lowest the one nearest the square's centre (by x plus z steps).
// out's height is then kept at -2.95 at least. 1 when the node can be drunk at: at least 3 water vertices in the
// square, and at least 3 dry ones there or more than 3 dry ones in the square 24 units each way. Retail quirk: the
// start value goes to out's z, while the search compares against out's height, which the caller provides.
int32_t diggablesurfaceInstGetValidDrinkableWaterPosAtAstarNodePos(const diggablesurfaceInst_s* surface, mlVec* out, const mlVec* nodePos) {
  const float nodeX = nodePos->x;
  const float nodeZ = nodePos->z;
  const float highX = nodeX + kDrinkSearch;
  const float highZ = nodeZ + kDrinkSearch;
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(nodeX - kDrinkSearch), Int(nodeZ - kDrinkSearch), &x0, &z0);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(highX), Int(highZ), &x1, &z1);
  const int32_t centreX = (x1 - x0) / 2 + x0;
  const int32_t centreZ = (z1 - z0) / 2 + z0;
  out->z = kNoHeightYet;
  int32_t water = 0;
  int32_t dry = 0;
  int32_t nearest = 9999;
  for (int32_t x = x0; x <= x1; ++x) {
    for (int32_t z = z0; z <= z1; ++z) {
      const float height = surface->field.heightField[Vertex(x, z)];
      if (height > kWaterHeight) {
        ++dry;
        continue;
      }
      ++water;
      const float lowest = out->y;
      const float y = ClampHeight(height);
      if (!(y < lowest)) {
        if (y < lowest - kSameHeight || y > lowest + kSameHeight) {
          continue;
        }
        const int32_t steps = Absolute(static_cast<int32_t>(static_cast<uint32_t>(z) - static_cast<uint32_t>(centreZ))) + Absolute(static_cast<int32_t>(static_cast<uint32_t>(x) - static_cast<uint32_t>(centreX)));
        if (!(steps < nearest)) {
          continue;
        }
        nearest = steps;
      }
      const float half = surface->width * 0.5f;
      *out = {VertexToWorld(x, surface->width, half), y, VertexToWorld(z, surface->width, half)};
    }
  }
  out->y = std::max(out->y, kWaterHeight);
  if (water < 3) {
    return 0;
  }
  if (dry >= 3) {
    return 1;
  }
  uint32_t total;
  const int32_t rectangleWater = diggablesurfaceInstGetNumVerticesInRectangleOfTypes(surface, nodePos, kDrinkCheckHalf, kDrinkCheckHalf, kSurfaceShallowWater, kSurfaceDeepWater, &total);
  return static_cast<int32_t>(total) - rectangleWater > 3 ? 1 : 0;
}
DETIP_NATIVE(sub_822FEA60, diggablesurfaceInstGetValidDrinkableWaterPosAtAstarNodePos);

// diggablesurfaceInstGetDrinkSourceFromWorldPosition(surface, pos): the drink source of the 16 unit cell under pos (the
// cells centred on the surface, clamped to its side), null when the surface has no drink sources.
scene::scenePinataFoodSource_s* diggablesurfaceInstGetDrinkSourceFromWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos) {
  const Ptr<scene::scenePinataFoodSource_s>* sources = surface->drinkSources;
  if (sources == nullptr) {
    return nullptr;
  }
  const int32_t side = surface->maxNumAstarUnitsPerSide;
  const float halfSide = static_cast<float>(side) * 0.5f;
  const int32_t cellX = Int((pos->x - kDrinkSearch) * kDrinkCellsPerUnit + halfSide);
  const int32_t cellZ = Int((pos->z - kDrinkSearch) * kDrinkCellsPerUnit + halfSide);
  const int32_t last = side - 1;
  const int32_t x = cellX < 0 ? 0 : (std::min(cellX, last));
  const int32_t z = cellZ < 0 ? 0 : (std::min(cellZ, last));
  return sources[static_cast<uint32_t>(side) * static_cast<uint32_t>(z) + static_cast<uint32_t>(x)];
}
DETIP_NATIVE(sub_822FED20, diggablesurfaceInstGetDrinkSourceFromWorldPosition);

// diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, pos) (IDA: supportPinataBifRepositionOnDiggableSurface,
// a neighbour's name): the height of the vertex nearest pos. A floor hit test of the segment from 0.5 above pos to 0.5
// below runs first, but its result is never used (the beta kept the hit's height and then returned the vertex's too).
float diggablesurfaceInstGetSurfaceHeightFromWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos) {
  const float posX = pos->x;
  const float posZ = pos->z;
  int32_t vertexX;
  int32_t vertexZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(posX), Int(posZ), &vertexX, &vertexZ);
  const mlVec start{posX, pos->y + kProbe, pos->z};
  const mlVec end{posX, pos->y - kProbe, pos->z};
  hit::HitResult_s unused;
  diggablesurfaceHitsTestMovingPoint(surface, &start, &end, kFloorMask, 0, &unused);
  return surface->field.heightField[Vertex(vertexX, vertexZ)];
}
DETIP_NATIVE(sub_822FEF40, diggablesurfaceInstGetSurfaceHeightFromWorldPosition);

// diggablesurfaceInstCalculateNBT(surface, x, z, normal, binormal, tangent): the vertex's frame from its neighbours:
// binormal toward x + 1, tangent toward z + 1 (both scaled by the fast reciprocal square root), normal their cross
// product, normalised. On the grid's edge: up, x and z.
void diggablesurfaceInstCalculateNBT(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, mlVec* normal, mlVec* binormal, mlVec* tangent) {
  if (x == 0 || x == kLastVertex || z == 0 || z == kLastVertex) {
    *normal = {0.0f, 1.0f, 0.0f};
    *binormal = {1.0f, 0.0f, 0.0f};
    *tangent = {0.0f, 0.0f, 1.0f};
    return;
  }
  mlVec here;
  mlVec nextX;
  mlVec nextZ;
  diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x, z, &here);
  diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x + 1, z, &nextX);
  diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x, z + 1, &nextZ);
  const mlVec alongX = nextX - here;
  const mlVec alongZ = nextZ - here;
  *binormal = alongX * ml::mlFastInvSqrt(LengthSq(alongX));
  *tangent = alongZ * ml::mlFastInvSqrt(LengthSq(alongZ));
  *normal = Cross(*tangent, *binormal);
  ml::mlVecMeNormalize(normal);
}
DETIP_NATIVE(sub_822FF1A0, diggablesurfaceInstCalculateNBT);

// diggablesurfaceInstCalculateCompressedNBT(surface, x, z, normal, binormal, tangent): the vertex's frame packed into
// three words, 10 bits a component (Pack).
void diggablesurfaceInstCalculateCompressedNBT(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, uint32_t* normal, uint32_t* binormal, uint32_t* tangent) {
  mlVec frameNormal;
  mlVec frameBinormal;
  mlVec frameTangent;
  diggablesurfaceInstCalculateNBT(surface, x, z, &frameNormal, &frameBinormal, &frameTangent);
  const uint32_t packedNormal = Pack(frameNormal);
  const uint32_t packedBinormal = Pack(frameBinormal);
  const uint32_t packedTangent = Pack(frameTangent);
  *normal = packedNormal;
  *binormal = packedBinormal;
  *tangent = packedTangent;
}
DETIP_NATIVE(sub_822FF318, diggablesurfaceInstCalculateCompressedNBT);

// meTickTagCountCache(surface): with the cache dirty, the vertices of each surface tag inside the garden's half width
// counted again; a tag found for the first time unlocks its journal entry. The cache is clean afterwards.
void meTickTagCountCache(diggablesurfaceInst_s* surface) {
  if (surface->tagCountCacheInvalid == 0) {
    return;
  }
  const float halfWidth = static_cast<float>(garden::gardenMainGetHalfSize(surface->garden));
  std::memset(surface->tagCounts, 0, sizeof(surface->tagCounts));
  const int32_t low = fpu::ConvertToInt32TowardZero(-static_cast<double>(halfWidth));
  int32_t x0;
  int32_t z0;
  int32_t x1;
  int32_t z1;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, low, low, &x0, &z0);
  const int32_t high = Int(halfWidth);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, high, high, &x1, &z1);
  for (int32_t x = x0; x <= x1; ++x) {
    for (int32_t z = z0; z <= z1; ++z) {
      const uint32_t tag = diggablesurfaceInstGetSurfaceTypeAtVertex(surface, x, z);
      const uint32_t counted = ++surface->tagCounts[tag - kSurfaceSoil];
      if (counted == 1) {
        support::supportPinataMsg_Send_JournalEntryUnlock(static_cast<int32_t>(tag));
      }
    }
  }
  surface->tagCountCacheInvalid = 0;
}
DETIP_NATIVE(sub_82300098, meTickTagCountCache);

// diggablesurfaceInstExcludeArea(surface, avatar, pos, radius, exclude): the vertices within radius of pos (and a
// vertex round the box) counted in or out of the exclusion field. A vertex excluded for the first time loses its long
// grass (field and fin vertex). The changed vertex box grows to hold the area.
void diggablesurfaceInstExcludeArea(diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, const mlVec* pos, float radius, uint32_t exclude) {
  diggablesurfaceFinVertex_s* finVertices = nullptr;  // left null when the fin buffer is already locked
  const float posX = pos->x;
  const float posZ = pos->z;
  const float highX = posX + radius;
  const float highZ = posZ + radius;
  int32_t lowVertexX;
  int32_t lowVertexZ;
  int32_t highVertexX;
  int32_t highVertexZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(posX - radius), Int(posZ - radius), &lowVertexX, &lowVertexZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(highX), Int(highZ), &highVertexX, &highVertexZ);
  const int32_t x0 = ClampVertex(lowVertexX - 1);
  const int32_t z0 = ClampVertex(lowVertexZ - 1);
  const int32_t x1 = ClampVertex(highVertexX + 1);
  const int32_t z1 = ClampVertex(highVertexZ + 1);
  diggableSurfaceLockVB(surface, surface->finIndex, &finVertices);
  for (int32_t z = z0; z <= z1; ++z) {
    for (int32_t x = x0; x <= x1; ++x) {
      const float spacing = surface->width;
      const float halfSpacing = spacing * 0.5f;
      const float awayX = VertexToWorld(x, spacing, halfSpacing) - posX;
      const float awayZ = VertexToWorld(z, spacing, halfSpacing) - posZ;
      if (awayX * awayX + awayZ * awayZ > radius * radius) {
        continue;
      }
      const uint32_t vertex = Vertex(x, z);
      uint32_t& covered = surface->field.exclusionField[vertex];
      if (exclude == 0) {
        --covered;
        continue;
      }
      if (covered == 0) {
        surface->field.longGrassLengthField[vertex] = 0.0f;
        if (diggablesurfaceFinVertex_s* fin = FinVertex(finVertices, x, z); fin != nullptr) {
          fin->longGrass = 0;
        }
      }
      ++covered;
    }
  }
  diggableSurfaceUnlockVB(surface, surface->finIndex);  // inlined by the original
  diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1);
}
DETIP_NATIVE(sub_823001C8, diggablesurfaceInstExcludeArea);

// diggableSurfaceGenerateMud(surface, x, z): the vertex's mud from the vertices 4 steps round it (a 9 by 9 square,
// clamped onto the grid) deeper than -4: 0.2 for each (0.04 times 5), at most 1.
void diggableSurfaceGenerateMud(diggablesurfaceInst_s* surface, int32_t x, int32_t z) {
  const int32_t x0 = ClampVertex(x - kMudReach);
  const int32_t z0 = ClampVertex(z - kMudReach);
  const int32_t x1 = ClampVertex(x + kMudReach);
  const int32_t z1 = ClampVertex(z + kMudReach);
  float wet = 0.0f;
  for (int32_t vx = x0; vx <= x1; ++vx) {
    for (int32_t vz = z0; vz <= z1; ++vz) {
      if (surface->field.heightField[Vertex(vx, vz)] < kMudDepth) {
        wet += kMudPerWetVertex;
      }
    }
  }
  const float scaled = wet * kMudScale;
  surface->field.mudField[Vertex(x, z)] = std::min(std::max(0.0f, scaled), 1.0f);
}
DETIP_NATIVE(sub_823004E8, diggableSurfaceGenerateMud);

namespace {

// The structure node types the ground's serialisers use (the guest's serialiseTreeNodeTypeGetSerialiseFunction table
// has its own three), as the original loads them: negative numbers whose low half word is the type.
constexpr uint32_t kTypeState = 0xFFFFB3B6;                       // -19530
constexpr uint32_t kTypeField = 0xFFFFB3B7;                       // -19529
constexpr uint32_t kTypePerimeterTargetTextureSet = 0xFFFFB3B8;   // -19528
constexpr uint32_t kTypeParams = 0xFFFFB3B9;                      // -19527
constexpr uint32_t kTypeAssetString = 1001;                       // a 128 byte asset id string
constexpr uint32_t kTypeAssetId = 1002;                           // an 8 byte asset id
constexpr uint32_t kTypeInPlace = 19;                             // a structure written in place, no pointer of its own

constexpr uint32_t kAssetIdBytes = 8;
constexpr uint32_t kAssetStringBytes = 128;

// serialiseStreamRW_Failed, inlined: a read stream clears the member it could not read, and the stream is marked
// failed.
void SerialiseFailed(serialise::serialiseStream_s* stream, void* member, uint32_t size) {
  if (stream->streamType == serialise::kStreamRead && member != nullptr) {
    gl::glMemClear1(member, 0, size);
  }
  stream->success = 0;
}

// A member of `size` bytes as a registered structure: its begin, serialise(stream, member), its end; a failed begin or
// end is SerialiseFailed.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t type, uint32_t size, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, type, 1) != 0) {
    serialise(stream, member);
    if (serialise::serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  SerialiseFailed(stream, member, size);
}

// An asset id member and an asset id string member.
void SerialiseAssetId(serialise::serialiseStream_s* stream, uint8_t* aid, const char* name) {
  SerialiseMember(stream, aid, name, kTypeAssetId, kAssetIdBytes, audio::assetId_Serialise);
}

void SerialiseAssetString(serialise::serialiseStream_s* stream, char* text, const char* name) {
  SerialiseMember(stream, text, name, kTypeAssetString, kAssetStringBytes, audio::assetIdText_Serialise);
}

}  // namespace

// diggableSurfaceFieldSerialise(stream, field): the field block's grids as raw blocks of big endian words (66564 bytes
// each), in their order in memory: heightField, grassLengthField, longGrassLengthField, driedGroundField, mudField,
// sandField, snowField (floats), snowAreaField (64 words) and plantField (words). The exclusion field after them is not
// saved. Returns 1.
int32_t diggableSurfaceFieldSerialise(serialise::serialiseStream_s* stream, diggableSurfaceField_s* field) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(diggableSurfaceField_s));
  RWBlockArray(stream, field->heightField, kGridVertices, "heightField");
  RWBlockArray(stream, field->grassLengthField, kGridVertices, "grassLengthField");
  RWBlockArray(stream, field->longGrassLengthField, kGridVertices, "longGrassLengthField");
  RWBlockArray(stream, field->driedGroundField, kGridVertices, "driedGroundField");
  RWBlockArray(stream, field->mudField, kGridVertices, "mudField");
  RWBlockArray(stream, field->sandField, kGridVertices, "sandField");
  RWBlockArray(stream, field->snowField, kGridVertices, "snowField");
  RWBlockArray(stream, field->snowAreaField, kSnowAreaCells * kSnowAreaCells, "snowAreaField");
  RWBlockArray(stream, field->plantField, kGridVertices, "plantField");
  return 1;
}
DETIP_NATIVE(sub_82300708, diggableSurfaceFieldSerialise);

// diggableSurfaceStateSerialise(stream, surface): the ground's saved state: width, rainToSnowEnable,
// snowAreaFieldDirty, lastSnowIntensity, the 16 perimeter target texture sets (as empty registered structures: their
// textures are not saved), their count, the field block, the five vertex counts, the white line's distance and
// thickness, and maxNumAstarUnitsPerSide. A read marks the tag count cache invalid. Returns 1.
int32_t diggableSurfaceStateSerialise(serialise::serialiseStream_s* stream, diggablesurfaceInst_s* surface) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(diggablesurfaceInst_s));
  RWFloat(stream, &surface->width, "width");
  RWBool(stream, &surface->rainToSnowEnable, "rainToSnowEnable");
  RWBool(stream, &surface->snowAreaFieldDirty, "snowAreaFieldDirty");
  RWFloat(stream, &surface->lastSnowIntensity, "lastSnowIntensity");
  stream->isSerialisingLoop = 1;
  for (diggablesurfacePerimeterSet_s& set : surface->perimeterSets) {
    if (serialiseStreamRW_BeginStructureX(stream, &set, "perimeterTargetTextureSetList", kTypePerimeterTargetTextureSet, 1) != 0) {
      serialiseStreamSetStructureSizeIfUnset(stream, sizeof(diggablesurfacePerimeterSet_s));
      if (serialiseStreamRW_EndStructureX2(stream) != 0) {
        continue;
      }
    }
    SerialiseFailed(stream, &set, sizeof(diggablesurfacePerimeterSet_s));
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &surface->perimeterSetCount, "perimeterTargetTextureSetListSize");
  SerialiseMember(stream, &surface->field, "field", kTypeField, sizeof(diggableSurfaceField_s), diggableSurfaceFieldSerialise);
  RWInt(stream, &surface->numVerticesWithGrass, "numVerticesWithGrass");
  RWInt(stream, &surface->numVerticesWithDriedGrass, "numVerticesWithDriedGrass");
  RWInt(stream, &surface->numVerticesShallowWater, "numVerticesShallowWater");
  RWInt(stream, &surface->numVerticesDeepWater, "numVerticesDeepWater");
  RWInt(stream, &surface->numVerticesPlant, "numVerticesPlant");
  RWFloat(stream, &surface->whiteLineDistanceFromCentre, "whiteLineDistanceFromCentre");
  RWFloat(stream, &surface->whiteLineThickness, "whiteLineThickness");
  RWInt(stream, &surface->maxNumAstarUnitsPerSide, "maxNumAstarUnitsPerSide");
  if (stream->streamType == kStreamRead) {
    surface->tagCountCacheInvalid = 1;
    modding::packets::ForgetLayer(surface);  // native only: the mods' packets poured on it are gone
  }
  return 1;
}
DETIP_NATIVE(sub_82300848, diggableSurfaceStateSerialise);

// diggableSurfaceParamsSerialise(stream, params): the ground's setup: fifteen texture asset ids, the dry grass model
// and secondary target filter strings, and the ice structure (in place) with its three texture ids. Returns 1.
int32_t diggableSurfaceParamsSerialise(serialise::serialiseStream_s* stream, diggableSurfaceParams_s* params) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(diggableSurfaceParams_s));
  SerialiseAssetId(stream, params->textureAid, "textureAid");
  SerialiseAssetId(stream, params->layerAid, "layerAid");
  SerialiseAssetId(stream, params->grassFurAid, "grassFurAid");
  SerialiseAssetId(stream, params->grassTextureAid, "grassTextureAid");
  SerialiseAssetId(stream, params->normalMapAid, "normalMapAid");
  SerialiseAssetId(stream, params->waterBumpTexture1Aid, "waterBumpTexture1Aid");
  SerialiseAssetId(stream, params->waterBumpTexture2Aid, "waterBumpTexture2Aid");
  SerialiseAssetId(stream, params->heightMapAid, "heightMapAid");
  SerialiseAssetId(stream, params->occMapAid, "occMapAid");
  SerialiseAssetId(stream, params->grassTipTextureAid, "grassTipTextureAid");
  SerialiseAssetId(stream, params->longGrassTextureAid, "longGrassTextureAid");
  SerialiseAssetId(stream, params->sandTextureAid, "sandTextureAid");
  SerialiseAssetId(stream, params->sandNormalMapAid, "sandNormalMapAid");
  SerialiseAssetId(stream, params->snowTextureAid, "snowTextureAid");
  SerialiseAssetId(stream, params->snowNormalMapAid, "snowNormalMapAid");
  SerialiseAssetString(stream, params->dryGrassModelFilter, "dryGrassModelFilter");
  SerialiseAssetString(stream, params->secondaryTargetFilters, "secondaryTargetFilters");
  diggableSurfaceParamsIce_s* const ice = &params->ice;
  if (serialiseStreamRW_BeginStructureX(stream, ice, "ice", kTypeInPlace, 0) == 0) {
    SerialiseFailed(stream, ice, sizeof(diggableSurfaceParamsIce_s));
    return 1;
  }
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(diggableSurfaceParamsIce_s));
  SerialiseAssetId(stream, ice->iceEarthTexture, "iceEarthTexture");
  SerialiseAssetId(stream, ice->iceEarthHeightMapTexture, "iceEarthHeightMapTexture");
  SerialiseAssetId(stream, ice->iceSnowAlphaTexture, "iceSnowAlphaTexture");
  serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_82300DC0, diggableSurfaceParamsSerialise);

// The ground's structure types installed in the serialise node type table, as the guest's constant table has them
// (native only). Run once before a save is loaded.
void diggableSurfaceSerialiseInstall() {
  using serialise::serialiseTreeNodeTypeSetSerialiseFunction;
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kTypeState), serialise::SerialiseFuncOf<diggablesurfaceInst_s, diggableSurfaceStateSerialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kTypeField), serialise::SerialiseFuncOf<diggableSurfaceField_s, diggableSurfaceFieldSerialise>);
  serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kTypeParams), serialise::SerialiseFuncOf<diggableSurfaceParams_s, diggableSurfaceParamsSerialise>);
}

// Construction and destruction, the fin, hit and patch buffers built from the fields, the tessellation factor pass and
// the field texture upload (wave 4). The GPU resources go through the render device interface
// (game/draw/draw_device_pending.h); the garden setup unit is read through the record structs of
// diggablesurface_last.h.

namespace {

constexpr float kStartGrass = 0.75f;                                      // 0x8212BF74
constexpr float kRandomHeightBase = 2.0f;                                 // 0x820E6F80
constexpr float kSmoothing = std::bit_cast<float>(0x3E4CCCCDu);           // 0.2, 0x820C92DC
constexpr float kBrightnessRange = std::bit_cast<float>(0x3E99999Au);     // 0.3, 0x8210AA10
constexpr float kBrightnessLow = std::bit_cast<float>(0x3F333333u);       // 0.7, 0x8204E438
constexpr float kWaterA = std::bit_cast<float>(0x3F59999Au);              // 0.85, 0x82BF7BF8
constexpr float kWaterB = 25.0f;                                          // 0x8212D030
constexpr float kWaterC = 6.0f;                                           // 0x821319B0
constexpr float kWhiteLineDistance = 0.25f;                               // 0x8212F904
constexpr float kWhiteLineThickness = std::bit_cast<float>(0x3BA3D70Au);  // 0.005, 0x82161910
constexpr float kWaterLevelA = std::bit_cast<float>(0x3DA3D70Au);         // 0.08, 0x821611E4
constexpr float kWaterLevelB = std::bit_cast<float>(0x3DF5C28Fu);         // 0.12, 0x82161BE8
constexpr float kWaterLevelC = 20000.0f;                                  // 0x8215C728
constexpr float kInitialSnowLevel = 0.5f;                                 // 0x820CC70C
constexpr float kSnowNow = -1.0f;                                         // 0x820F5ABC, no blend time
constexpr float kPerHeightRange = std::bit_cast<float>(0x3C638E39u);      // 0x82161B90, 1 / 72

constexpr const char* kDirtFloorName = "aid_texture_pinata_misc_dirtfloor";
constexpr const char* kDirtFloorHeightMapName = "aid_texture_pinata_misc_dirtfloorheightmap";
constexpr const char* kSnowIceAlphaName = "aid_texture_pinata_misc_snowicealpha";
constexpr const char* kSetColourFormat = "aid_texture_pinata_background_secondarytargets_%s_%scolour";
constexpr const char* kSetHeightMapFormat = "aid_texture_pinata_background_secondarytargets_%s_%sheightmap";
constexpr const char* kSetNormalMapFormat = "aid_texture_pinata_background_secondarytargets_%s_%snormalmap";
constexpr const char* kSetOcclusionMapFormat = "aid_texture_pinata_background_secondarytargets_%s_%socclusionmap";
constexpr const char* kEvergreenRock = "evergreenrock";

constexpr int32_t kGardenSetupUnit = 10;
constexpr int32_t kFirstSurfaceTag = 664;
constexpr uint32_t kAssetIdTextBytes = 128;

// The GPU resources: the formats and sizes the original creates them with.
constexpr uint32_t kTextureFormat = 0x18280186;      // A8R8G8B8, tiled
constexpr uint32_t kFinVertexBufferBytes = 0x61818;  // 129 * 129 * 24
constexpr uint32_t kFinIndexBufferBytes = 0x20400;   // 66048 16 bit indices
constexpr uint32_t kPatchVertexBufferBytes = 4624;
constexpr uint32_t kFactorBufferBytes = 4096;
constexpr uint32_t kVertexBufferCommon = 0x00500001;
constexpr uint32_t kFactorBufferCommon = 0x00100001;
constexpr uint32_t kFinVertexSizeWord = 0x006181A1;
constexpr uint32_t kPatchVertexSizeWord = 0x00012121;
constexpr uint32_t kFactorSizeWord = 0x00010021;
constexpr uint32_t kFactorIndexUsage = 512;
constexpr uint32_t kFactorIndexFormat = 6;  // 32 bit indices
constexpr uint32_t kFieldTextureUsage = 512;

// The tessellation factor pass: 256 patches, one point each.
constexpr uint32_t kPatchCount = 256;
constexpr uint32_t kPatchVertexStride = 16;
constexpr uint32_t kPrimitivePointList = 1;
constexpr uint32_t kConstantCamera = 254;
constexpr uint32_t kConstantExportStream = 255;

// The ice part of the params as Init reads it (diggableSurfaceParamsIce_s.unknown_18, params +400 to +455).
struct IceSettings {
  uint32_t enable;    // +400
  uint8_t colour[4];  // +404 red, green, blue
  float paramsB[7];   // +408
  float paramsA[2];   // +436
  float paramsC[2];   // +444
  uint32_t unknown_34;
};
static_assert(sizeof(IceSettings) == sizeof(diggableSurfaceParamsIce_s::unknown_18));

// The float16 the console's vector pack (vpkd3d128 FLOAT16) makes of a float: truncated, saturated at 0x7FFF with no
// infinities, values too small for a normal half flushed to zero.
uint16_t Float16(float value) {
  const uint32_t bits = std::bit_cast<uint32_t>(value);
  const uint32_t sign = (bits >> 16) & 0x8000u;
  const uint32_t magnitude = bits & 0x7FFFFFFFu;
  if (magnitude > 0x477FE000u) {
    return static_cast<uint16_t>(sign | 0x7FFFu);
  }
  const uint32_t exponent = magnitude >> 23;
  if (exponent <= 0x70u) {
    return static_cast<uint16_t>(sign);
  }
  return static_cast<uint16_t>(sign | (((exponent - 0x70u) << 10) + ((magnitude & 0x7FE000u) >> 13)));
}

// A value already scaled to 0..255 as a byte: kept in [0, 255] by two selects (a NaN gives 0), the low byte of fctidz.
uint8_t ScaledByte(float scaled) {
  return static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(std::min(std::max(0.0f, scaled), kByte)));
}

// At most size - 1 characters of text copied into dst and terminated (the guest's strncpy_s with a count of size - 1).
void CopyText(char* dst, uint32_t size, const char* text) {
  const size_t length = strnlen(text, size - 1);
  std::memcpy(dst, text, length);
  dst[length] = '\0';
}

db::dbTexture_s* OpenAid(const uint8_t* aid) {
  return static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(aid));
}

// A perimeter texture set's texture by name: the set's name twice into the format, copied into an asset id text and
// opened. (The guest's sprintf_s and strncpy_s, done with the standard library.)
db::dbTexture_s* OpenSetTexture(const char* format, const char* name) {
  char printed[1024];
  std::snprintf(printed, sizeof(printed), format, name, name);
  char aid[kAssetIdTextBytes] = {};
  CopyText(aid, kAssetIdTextBytes, printed);
  return static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
}

// A default texture by name when the params gave none.
void OpenDefault(Ptr<db::dbTexture_s>& texture, const char* name) {
  if (texture != nullptr) {
    return;
  }
  char aid[kAssetIdTextBytes] = {};
  asset::assetIdPrintf(aid, name);
  texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
}

// The garden setup unit of the garden scene's first background's model, null without a background or the unit.
const diggablesurfaceSetupUnit_s* GardenSetupUnit(const garden::gardenMain_s* garden) {
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden->scene);
  if (background == nullptr) {
    return nullptr;
  }
  return static_cast<const diggablesurfaceSetupUnit_s*>(db::meGetUnit(background->_model.model, kGardenSetupUnit));
}

// The setup unit's vertex record of (x, z), its stride and array read again each time as the original does.
const diggablesurfaceSetupVertex_s& SetupVertex(const diggablesurfaceSetupUnit_s* unit, int32_t x, int32_t z) {
  return unit->vertices[unit->rowStride * x + z];
}

// Whether the mesh is nearer the patch's centre than the best one so far, by box centres.
bool IsNearerPatch(const diggablesurfaceSetupPatchMesh_s& patch, const diggablesurfaceSetupPerimeterMesh_s& mesh, const diggablesurfaceSetupPerimeterMesh_s& best) {
  const mlVec centre = (patch.min + patch.max) * 0.5f;
  return Distance((mesh.min + mesh.max) * 0.5f, centre) < Distance((best.min + best.max) * 0.5f, centre);
}

// The fields of a garden with a setup unit: every vertex from its record (height, 1 - dried, long grass, grass, snow,
// sand), a garden that starts with grass grown over its playable middle (the share of the width, tapered at its edges
// unless the garden is full size), dried ground cleared there and in just for fun, tapered in from the edges in the
// tutorial. The garden's starts with grass word (+96, native growthAnims) is cleared afterwards.
void FillFieldsFromSetup(diggablesurfaceInst_s* surface, garden::gardenMain_s* garden, const diggablesurfaceSetupUnit_s* unit) {
  diggableSurfaceField_s& field = surface->field;
  const int32_t startsWithGrass = garden->growthAnims;
  uint32_t grassLow = 0;
  uint32_t grassHigh = 0;
  bool fullSize = false;
  if (startsWithGrass != 0) {
    const float maxWidth = static_cast<float>(garden->gardenMaxWidth);
    const float width = static_cast<float>(garden->gardenWidth);
    const float share = (width / maxWidth) * kVerticesPerSide;
    const uint32_t across = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(share));
    grassLow = (129u - across) >> 1;
    grassHigh = 129u - grassLow;
    fullSize = width == maxWidth;
  }
  const int32_t justForFun = player::playerInstGetJustForFunFlag();
  const int32_t tutorial = player::playerInstGetTutorialFlag();
  for (int32_t z = 0; z < kVertices; ++z) {
    for (int32_t x = 0; x < kVertices; ++x) {
      bool inGrass = false;
      if (startsWithGrass != 0 && x >= static_cast<int32_t>(grassLow) && x < static_cast<int32_t>(grassHigh)) {
        inGrass = ml::mlIntInRange(z, static_cast<int32_t>(grassLow), static_cast<int32_t>(grassHigh));
      }
      const uint32_t vertex = Vertex(x, z);
      field.heightField[vertex] = SetupVertex(unit, x, z).height;
      if (!inGrass) {
        field.grassLengthField[vertex] = SetupVertex(unit, x, z).grass;
      } else if (fullSize) {
        field.grassLengthField[vertex] = kStartGrass;
      } else {
        field.grassLengthField[vertex] = meGetTaperedSurfaceValue(static_cast<uint32_t>(x), static_cast<uint32_t>(z), 5u, grassLow, grassHigh) * kStartGrass;
      }
      field.longGrassLengthField[vertex] = SetupVertex(unit, x, z).longGrass;
      if (justForFun != 0 || inGrass) {
        field.driedGroundField[vertex] = 0.0f;
      } else if (tutorial != 0) {
        field.driedGroundField[vertex] = meGetTaperedSurfaceValue(static_cast<uint32_t>(x), static_cast<uint32_t>(z), 10u, 0u, 129u);
      } else {
        field.driedGroundField[vertex] = 1.0f - SetupVertex(unit, x, z).undried;
      }
      field.mudField[vertex] = 0.0f;
      field.plantField[vertex] = 0;
      field.sandField[vertex] = SetupVertex(unit, x, z).sand;
      field.exclusionField[vertex] = 0;
      field.snowField[vertex] = SetupVertex(unit, x, z).snow;
    }
  }
  garden->growthAnims = 0;
}

// The perimeter target texture sets, one per perimeter mesh of the setup unit: colour, normal, occlusion and height
// maps by the mesh's set name; the evergreenrock sets take the garden's own normal, occlusion and height maps.
void OpenPerimeterSets(diggablesurfaceInst_s* surface, const diggableSurfaceParams_s* params, const diggablesurfaceSetupUnit_s* unit) {
  const int32_t count = unit->perimeterCount;
  if (count == 0) {
    return;
  }
  surface->perimeterSetCount = static_cast<uint32_t>(count);
  for (int32_t k = 0; k < unit->perimeterCount; ++k) {
    diggablesurfacePerimeterSet_s& set = surface->perimeterSets[k];
    const char* name = unit->perimeterMeshes[k].setName;
    if (name == nullptr) {
      set.colour = nullptr;
      set.normalMap = nullptr;
      set.occlusionMap = nullptr;
      set.heightMap = nullptr;
      continue;
    }
    set.colour = OpenSetTexture(kSetColourFormat, name);
    if (std::strstr(unit->perimeterMeshes[k].setName, kEvergreenRock) != nullptr) {
      set.heightMap = OpenAid(params->heightMapAid);
      set.normalMap = OpenAid(params->normalMapAid);
      set.occlusionMap = OpenAid(params->occMapAid);
    } else {
      set.heightMap = OpenSetTexture(kSetHeightMapFormat, unit->perimeterMeshes[k].setName);
      set.normalMap = OpenSetTexture(kSetNormalMapFormat, unit->perimeterMeshes[k].setName);
      set.occlusionMap = OpenSetTexture(kSetOcclusionMapFormat, unit->perimeterMeshes[k].setName);
    }
  }
}

// The fields of a garden without a setup unit: flat dried ground, the inner heights 2 to 3 at random, then smoothed in
// place (each inner vertex the mean of itself and its four neighbours, already smoothed ones included).
void FillFieldsDefault(diggablesurfaceInst_s* surface) {
  diggableSurfaceField_s& field = surface->field;
  for (int32_t z = 0; z < kVertices; ++z) {
    for (int32_t x = 0; x < kVertices; ++x) {
      const uint32_t vertex = Vertex(x, z);
      field.longGrassLengthField[vertex] = 0.0f;
      field.driedGroundField[vertex] = 1.0f;
      field.mudField[vertex] = 0.0f;
      field.plantField[vertex] = 0;
      field.sandField[vertex] = 0.0f;
      field.snowField[vertex] = 0.0f;
      field.exclusionField[vertex] = 0;
      field.heightField[vertex] = 0.0f;
      field.grassLengthField[vertex] = 0.0f;
      if (x > 0 && x < kLastVertex && z > 0 && z < kLastVertex) {
        field.heightField[vertex] = ml::RandomUnit() + kRandomHeightBase;
      }
    }
  }
  for (int32_t z = 1; z < kLastVertex; ++z) {
    for (int32_t x = 1; x < kLastVertex; ++x) {
      const uint32_t vertex = Vertex(x, z);
      const float across = field.heightField[vertex - kVertices] + field.heightField[vertex + kVertices];
      const float sum = ((across + field.heightField[vertex - 1]) + field.heightField[vertex + 1]) + field.heightField[vertex];
      field.heightField[vertex] = sum * kSmoothing;
    }
  }
}

// Each long grass patch mesh takes the perimeter set of the perimeter mesh whose box overlaps its own and whose centre
// is nearest its centre (only sets with a colour texture count); its texture slot takes that set's colour. A patch
// with none gets -1, and its texture slot null (the original reads the word 16 bytes before the sets as a texture,
// +220, rainToSnowEnable).
void MatchPatchesToPerimeterSets(diggablesurfaceInst_s* surface, const diggablesurfaceSetupUnit_s* unit) {
  for (int32_t p = 0; p < unit->patchCount; ++p) {
    const diggablesurfaceSetupPatchMesh_s& patch = unit->patchMeshes[p];
    int32_t best = -1;
    const diggablesurfaceSetupPerimeterMesh_s* bestMesh = nullptr;
    const int32_t count = unit->perimeterCount;
    for (int32_t k = 0; k < count; ++k) {
      const diggablesurfaceSetupPerimeterMesh_s& mesh = unit->perimeterMeshes[k];
      const bool overlaps = patch.min.x < mesh.max.x && patch.max.x > mesh.min.x && patch.min.y < mesh.max.y && patch.max.y > mesh.min.y && patch.min.z < mesh.max.z && patch.max.z > mesh.min.z;
      if (!overlaps || surface->perimeterSets[k].colour == nullptr) {
        continue;
      }
      if (best == -1 || IsNearerPatch(patch, mesh, *bestMesh)) {
        best = k;
        bestMesh = &mesh;
      }
    }
    surface->patchPerimeterSet[p] = best;
    surface->patchTextures[p] = best >= 0 ? surface->perimeterSets[best].colour.get() : nullptr;
  }
}

// The two long grass fin vertex buffers: each created, locked, every vertex given a random brightness (0.7 to 1, as a
// byte), then unlocked.
void CreateFinVertexBuffers(diggablesurfaceInst_s* surface) {
  for (uint32_t f = 0; f < 2; ++f) {
    surface->finVertexBuffers[f] = render::renderCreateVertexBuffer(kFinVertexBufferBytes, kVertexBufferCommon, kFinVertexSizeWord);
    diggablesurfaceFinVertex_s* data = nullptr;
    diggableSurfaceLockVB(surface, f, &data);
    surface->finLockedData[f] = data;
    diggablesurfaceFinVertex_s* vertex = surface->finLockedData[f];
    for (uint32_t n = 0; n < kGridVertices; ++n) {
      vertex->brightness = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero((ml::RandomUnit() * kBrightnessRange + kBrightnessLow) * kByte));
      ++vertex;
    }
    diggableSurfaceUnlockVB(surface, f);  // inlined by the original
  }
}

// The tessellation factor buffer: a vertex buffer the factor pass memexports into, an index buffer header over its
// memory for the tessellated draws, and the index buffer's address kept for the pass.
void CreateFactorBuffers(diggablesurfaceInst_s* surface) {
  surface->factorVertexBuffer = render::renderCreateVertexBuffer(kFactorBufferBytes, kFactorBufferCommon, kFactorSizeWord);
  surface->factorIndexBuffer = render::renderCreateIndexBufferOver(surface->factorVertexBuffer, kFactorBufferBytes, kFactorIndexUsage, kFactorIndexFormat);
  surface->factorAddress = render::renderIndexBufferGetGpuAddress(surface->factorIndexBuffer);
}

// The hit triangle lists: per quad (x, z) of a side of `cells` quads, at quad x * cells + z, the two triangles (x, z)
// (x + 1, z + 1) (x + 1, z) and (x, z) (x, z + 1) (x + 1, z + 1) as vertex indices z * (cells + 1) + x.
void BuildHitTriangles(diggablesurfaceHitTriangle_s (*triangles)[2], int32_t cells) {
  const int32_t across = cells + 1;
  for (int32_t z = 0; z < cells; ++z) {
    for (int32_t x = 0; x < cells; ++x) {
      const uint32_t a = static_cast<uint32_t>(z * across + x);
      diggablesurfaceHitTriangle_s* out = triangles[x * cells + z];
      out[0].corner[0] = static_cast<uint16_t>(a);
      out[0].corner[2] = static_cast<uint16_t>(a + 1);
      out[1].corner[0] = static_cast<uint16_t>(a);
      out[0].corner[1] = static_cast<uint16_t>(a + static_cast<uint32_t>(across) + 1);
      out[1].corner[1] = static_cast<uint16_t>(a + static_cast<uint32_t>(across));
      out[1].corner[2] = static_cast<uint16_t>(a + static_cast<uint32_t>(across) + 1);
    }
  }
}

// The full resolution hit vertices: vertex z * 129 + x at (world x, the clamped height, world z).
void BuildHitVertices(diggablesurfaceInst_s* surface) {
  for (int32_t z = 0; z < kVertices; ++z) {
    const float perZ = static_cast<float>(z) * kPerVertex;
    for (int32_t x = 0; x < kVertices; ++x) {
      mlVec& vertex = surface->hitGridVertices[CrossVertex(x, z)];
      vertex.x = static_cast<float>(x) * kPerVertex * surface->width - surface->width * 0.5f;
      const float height = surface->field.heightField[Vertex(x, z)];
      vertex.z = perZ * surface->width - surface->width * 0.5f;
      vertex.y = ClampHeight(height);
    }
  }
}

// Corner `corner` (0 to 5) of the first quad's two triangles.
const mlVec& HitVertex(const diggablesurfaceInst_s* surface, uint32_t corner) {
  return surface->hitGridVertices[surface->hitGridIndices[0][corner / 3].corner[corner % 3]];
}

// The inverse cross products of the first quad's two triangles (every quad of the grid has the same shape), each with
// its negative, for the barycentric lookups of the hit code.
void BuildTriangleAreaInverses(diggablesurfaceInst_s* surface) {
  const mlVec& v0 = HitVertex(surface, 0);
  const mlVec& v1 = HitVertex(surface, 1);
  const mlVec& v2 = HitVertex(surface, 2);
  const mlVec& v3 = HitVertex(surface, 3);
  const mlVec& v4 = HitVertex(surface, 4);
  const mlVec& v5 = HitVertex(surface, 5);
  const float a = (v1.x - v2.x) * (v0.z - v2.z);
  surface->baryRecipDenomLambda1[0] = 1.0f / ((v0.x - v2.x) * (v1.z - v2.z) - a);
  const float b = (v0.x - v2.x) * (v1.z - v2.z);
  surface->baryRecipDenomLambda2[0] = 1.0f / ((v1.x - v2.x) * (v0.z - v2.z) - b);
  const float c = (v4.x - v5.x) * (v3.z - v5.z);
  surface->baryRecipDenomLambda1[1] = 1.0f / ((v4.z - v5.z) * (v3.x - v5.x) - c);
  const float d = (v4.z - v5.z) * (v3.x - v5.x);
  surface->baryRecipDenomLambda2[1] = 1.0f / ((v4.x - v5.x) * (v3.z - v5.z) - d);
}

// One long grass fin vertex: position (world x, clamped height, world z), the compressed normal, dried ground and
// long grass as bytes (the other two stay as Init set them), and the float16 texture coordinate (x / 128, z / 128).
// Counts the vertex into the water and grass counters on the way.
void BuildFinVertex(diggablesurfaceInst_s* surface, diggablesurfaceFinVertex_s* vertex, int32_t x, int32_t z, float perZ) {
  const uint32_t index = Vertex(x, z);
  const diggableSurfaceField_s& field = surface->field;
  diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x, z, &vertex->position);
  vertex->texCoord[0] = Float16(static_cast<float>(x) * kPerVertex);
  vertex->texCoord[1] = Float16(perZ);
  uint32_t normal = 0;
  uint32_t binormal = 0;
  uint32_t tangent = 0;
  diggablesurfaceInstCalculateCompressedNBT(surface, x, z, &normal, &binormal, &tangent);
  vertex->normal = normal;
  const float depth = field.heightField[index];
  if (!(depth > kWaterHeight)) {
    if (depth > kDeepWaterHeight) {
      ++surface->numVerticesShallowWater;
    } else {
      ++surface->numVerticesDeepWater;
    }
  }
  if (!(field.grassLengthField[index] == 0.0f)) {
    ++surface->numVerticesWithGrass;
    if (field.driedGroundField[index] > 0.0f) {
      ++surface->numVerticesWithDriedGrass;
    }
  }
  vertex->dried = FieldByte(field.driedGroundField[index]);
  const float longGrass = field.longGrassLengthField[index];
  vertex->longGrass = longGrass == 0.0f ? uint8_t{0} : FieldByte(longGrass);
}

// The fin quads: each joins two neighbouring vertices v and w with their copies v + 16641 and w + 16641 in the doubled
// fin vertex buffer, as (v, v + 16641, w + 16641, w). Fins along X join vertex (x, z) and (x + 1, z) at quad z * 128 +
// x; fins along Z join (x, z) and (x, z + 1) at quad x * 128 + z.
void BuildFinQuads(uint16_t* alongX, uint16_t* alongZ) {
  for (uint32_t row = 0; row < static_cast<uint32_t>(kVertices); ++row) {
    for (uint32_t column = 0; column < static_cast<uint32_t>(kQuads); ++column) {
      const uint32_t quad = (row * static_cast<uint32_t>(kQuads) + column) * 4;
      const uint32_t v = row * static_cast<uint32_t>(kVertices) + column;
      alongX[quad + 0] = static_cast<uint16_t>(v);
      alongX[quad + 1] = static_cast<uint16_t>(v + kGridVertices);
      alongX[quad + 2] = static_cast<uint16_t>(v + kGridVertices + 1);
      alongX[quad + 3] = static_cast<uint16_t>(v + 1);
      const uint32_t w = column * static_cast<uint32_t>(kVertices) + row;
      alongZ[quad + 0] = static_cast<uint16_t>(w);
      alongZ[quad + 1] = static_cast<uint16_t>(w + kGridVertices);
      alongZ[quad + 2] = static_cast<uint16_t>(w + kGridVertices + static_cast<uint32_t>(kVertices));
      alongZ[quad + 3] = static_cast<uint16_t>(w + static_cast<uint32_t>(kVertices));
    }
  }
}

// The patch corners: per patch of 8 by 8 cells (patch z / 8 * 16 + x / 8), its corners (x0, z0) (x1, z0) (x0, z1)
// (x1, z1) in world units as FLOAT16_2. (The original also clamps a corner height it never stores.)
void BuildPatchCorners(diggablesurfaceInst_s* surface) {
  uint16_t* out = static_cast<uint16_t*>(render::renderLockVertexBuffer(surface->patchVertexBuffer));
  for (int32_t z0 = 0; z0 < kQuads; z0 += 8) {
    const float perZ0 = static_cast<float>(z0) * kPerVertex;
    const float perZ1 = static_cast<float>(z0 + 8) * kPerVertex;
    for (int32_t x0 = 0; x0 < kQuads; x0 += 8) {
      const float width = surface->width;
      const float worldX0 = static_cast<float>(x0) * kPerVertex * width - width * 0.5f;
      const float worldZ0 = perZ0 * width - width * 0.5f;
      const float worldX1 = static_cast<float>(x0 + 8) * kPerVertex * width - width * 0.5f;
      const float worldZ1 = perZ1 * width - width * 0.5f;
      out[0] = Float16(worldX0);
      out[1] = Float16(worldZ0);
      out[2] = Float16(worldX1);
      out[3] = Float16(worldZ0);
      out[4] = Float16(worldX0);
      out[5] = Float16(worldZ1);
      out[6] = Float16(worldX1);
      out[7] = Float16(worldZ1);
      out += 8;
    }
  }
  render::renderUnlockVertexBuffer(surface->patchVertexBuffer);
}

// The dirty rectangle's texels of the field textures: A (R height (h + 31) / 72, G dried, B grass, A mud, as the bytes
// 1, 2, 3, 0 of a texel) and B (sand, snow and two zeros), each value times 255 kept in 0..255 and truncated. The
// height is written for every texel of the rectangle, the rest only within the grid unless `anywhere`.
void EncodeDirtyRect(diggablesurfaceInst_s* surface, uint8_t* bitsA, uint8_t* bitsB, uint32_t anywhere) {
  const diggablesurfaceRect_s& rect = surface->dirtyRect;
  const diggableSurfaceField_s& field = surface->field;
  for (int32_t z = rect.minZ; !(z > rect.maxZ); ++z) {
    for (int32_t x = rect.minX; !(x > rect.maxX); ++x) {
      const uint32_t texel = TiledTexel(static_cast<uint32_t>(x), static_cast<uint32_t>(z)) * 4;
      uint8_t* a = bitsA + texel;
      const uint32_t vertex = Vertex(x, z);
      const float height = ClampHeight(field.heightField[vertex]);
      a[1] = ScaledByte((height - kLowestHeight) * kPerHeightRange * kByte);
      if (anywhere != 0 || (x >= 0 && x < kVertices && z >= 0 && z < kVertices)) {
        a[2] = ScaledByte(field.driedGroundField[vertex] * kByte);
        a[3] = ScaledByte(field.grassLengthField[vertex] * kByte);
        a[0] = ScaledByte(field.mudField[vertex] * kByte);
        uint8_t* b = bitsB + texel;
        b[1] = ScaledByte(field.sandField[vertex] * kByte);
        const float snow = field.snowField[vertex] * kByte;
        b[3] = 0;
        b[0] = 0;
        b[2] = ScaledByte(snow);
      }
    }
  }
}

}  // namespace

// diggableSurfaceInstInit(surface, params, garden): the surface built for a garden. Its textures opened from the params
// (with defaults for the ice), its state reset, the fields filled from the background model's garden setup unit (unit
// 10) or made up when there is none, the perimeter texture sets opened and matched to the long grass patches, the GPU
// buffers and field textures created and filled, the 14 surface tag stats opened, rain to snow enabled.
void diggableSurfaceInstInit(diggablesurfaceInst_s* surface, const diggableSurfaceParams_s* params, garden::gardenMain_s* garden) {
  modding::packets::ForgetLayer(surface);  // native only: an earlier surface may have had this address
  surface->floorTexture = OpenAid(params->textureAid);
  surface->layerTexture = OpenAid(params->layerAid);
  surface->grassFurTexture = OpenAid(params->grassFurAid);
  surface->grassTexture = OpenAid(params->grassTextureAid);
  surface->grassTipTexture = OpenAid(params->grassTipTextureAid);
  surface->normalMapTexture = OpenAid(params->normalMapAid);
  surface->waterBumpTexture1 = OpenAid(params->waterBumpTexture1Aid);
  surface->waterBumpTexture2 = OpenAid(params->waterBumpTexture2Aid);
  surface->heightMapTexture = OpenAid(params->heightMapAid);
  surface->occMapTexture = OpenAid(params->occMapAid);
  surface->longGrassTexture = OpenAid(params->longGrassTextureAid);
  surface->sandTexture = OpenAid(params->sandTextureAid);
  surface->sandNormalMapTexture = OpenAid(params->sandNormalMapAid);
  surface->snowTexture = OpenAid(params->snowTextureAid);
  surface->snowNormalMapTexture = OpenAid(params->snowNormalMapAid);
  surface->garden = garden;
  surface->width = static_cast<float>(garden->gardenMaxWidth);
  surface->numVerticesWithDriedGrass = 0;
  surface->numVerticesShallowWater = 0;
  surface->numVerticesPlant = 0;
  surface->numVerticesDeepWater = 0;
  surface->numVerticesWithGrass = 0;
  surface->fieldsDirty = 0;
  surface->haveGeneratedEnvCubemap = 0;
  surface->perimeterSetCount = 0;
  surface->drinkSources = nullptr;
  surface->fieldTexturePair = 0;
  surface->projectedTextureEnable = 0;
  surface->finIndex = 0;
  surface->pendingCopy = 0;
  surface->pendingPair = 0xFFFFFFFFu;
  surface->factorAddress = 0;
  surface->vertexBoxSet = 0;

  surface->iceEarthTexture = OpenAid(params->ice.iceEarthTexture);
  surface->iceEarthHeightMap = OpenAid(params->ice.iceEarthHeightMapTexture);
  surface->snowIceAlpha = OpenAid(params->ice.iceSnowAlphaTexture);
  IceSettings ice;
  std::memcpy(&ice, params->ice.unknown_18, sizeof(ice));
  surface->iceEnable = ice.enable;
  for (uint32_t channel = 0; channel < 3; ++channel) {
    surface->iceColour[channel] = static_cast<float>(ice.colour[channel]);
  }
  for (uint32_t i = 0; i < 7; ++i) {
    surface->iceParamsB[i] = ice.paramsB[i];
  }
  surface->iceParamsA[0] = ice.paramsA[0];
  surface->iceParamsA[1] = ice.paramsA[1];
  surface->iceParamsC[0] = ice.paramsC[0];
  surface->iceParamsC[1] = ice.paramsC[1];
  OpenDefault(surface->iceEarthTexture, kDirtFloorName);
  OpenDefault(surface->iceEarthHeightMap, kDirtFloorHeightMapName);
  OpenDefault(surface->snowIceAlpha, kSnowIceAlphaName);

  // Rain to snow starts off; a garden that is not the active scene gets its snow render level set at once.
  app::appScene_s* scene = surface->garden->scene;
  surface->alive = 1;
  surface->lastSnowIntensity = 0.0f;
  surface->waterParams[0] = kWaterA;
  surface->waterParams[1] = kWaterB;
  surface->waterParams[2] = kWaterC;
  weather::weatherObject_s* weatherObject = app::appSceneGetWeather(scene);
  if (scene != app::appSceneGetActiveScene()) {
    weatherObject->precipitationInstant = 1;
    weather::weatherSetSnowRenderLevel(weatherObject, kInitialSnowLevel, kSnowNow);
  }

  // diggablesurfaceInstResetAttributeTextureDirtyRectangle, inlined: the whole grid.
  surface->dirtyRect.minZ = 0;
  surface->dirtyRect.minX = 0;
  surface->dirtyRect.maxX = kLastVertex;
  surface->dirtyRect.maxZ = kLastVertex;
  surface->dirtyRectSet = 0;
  CopyText(surface->dryGrassModelFilter, sizeof(surface->dryGrassModelFilter), params->dryGrassModelFilter);

  const diggablesurfaceSetupUnit_s* unit = GardenSetupUnit(garden);
  surface->whiteLineDistanceFromCentre = kWhiteLineDistance;
  surface->whiteLineThickness = kWhiteLineThickness;
  surface->maxNumAstarUnitsPerSide = fpu::ConvertToInt32TowardZero(static_cast<double>(surface->width * 0.0625f));

  if (unit != nullptr) {
    FillFieldsFromSetup(surface, garden, unit);
    OpenPerimeterSets(surface, params, unit);
  } else {
    FillFieldsDefault(surface);
  }

  CreateFinVertexBuffers(surface);
  surface->finIndexBufferX = render::renderCreateIndexBuffer(kFinIndexBufferBytes);
  surface->finIndexBufferZ = render::renderCreateIndexBuffer(kFinIndexBufferBytes);
  if (unit != nullptr) {
    MatchPatchesToPerimeterSets(surface, unit);
  }
  surface->patchVertexBuffer = render::renderCreateVertexBuffer(kPatchVertexBufferBytes, kVertexBufferCommon, kPatchVertexSizeWord);
  for (uint32_t pair = 0; pair < 2; ++pair) {
    surface->fieldTextures[pair][0] = render::renderCreateTexture(kVertices, kVertices, 1, 1, kFieldTextureUsage, kTextureFormat);
    surface->fieldTextures[pair][1] = render::renderCreateTexture(kVertices, kVertices, 1, 1, kFieldTextureUsage, kTextureFormat);
  }
  CreateFactorBuffers(surface);

  // diggablesurfaceNetConstructor, inlined: no net units yet.
  surface->netUnits.prev = nullptr;
  surface->netUnits.next = nullptr;
  diggableSurfaceBuildFinBuffers(surface);
  diggableSurfaceUploadFields(surface, 1, 1, 1, 1, 0);
  diggableSurfaceUploadFields(surface, 0, 0, 1, 1, 1);
  for (uint32_t n = 0; n < kSurfaceTags; ++n) {
    surface->surfaceStats[n] = stats::meLoadStats(kFirstSurfaceTag + static_cast<int32_t>(n));
  }
  surface->rainToSnowEnable = 1;
  surface->waterLevels[0] = kWaterLevelA;
  surface->tagCountCacheInvalid = 1;
  surface->waterLevels[1] = kWaterLevelB;
  surface->waterLevels[2] = kWaterLevelC;
  meTickTagCountCache(surface);
  ds::dsList2ConstructX(&surface->monitorList, sizeof(Ptr<avatar::avatarInst_s>), 10, 0);  // blocks of avatar Ptrs (4 bytes on the guest)
}
DETIP_NATIVE(sub_822FA388, diggableSurfaceInstInit);

// diggablesurfaceInstDestructor(surface): every texture closed (the ice and the perimeter sets only when open), the
// drink sources removed and their grid freed, the GPU buffers and textures released, the net units freed, the surface
// tag stats let go, and the monitor list freed unless it keeps a spare.
void diggablesurfaceInstDestructor(diggablesurfaceInst_s* surface) {
  modding::packets::ForgetLayer(surface);  // native only
  for (const Ptr<db::dbTexture_s>* texture : {&surface->floorTexture, &surface->layerTexture, &surface->grassFurTexture, &surface->grassTexture, &surface->grassTipTexture, &surface->normalMapTexture, &surface->waterBumpTexture1, &surface->waterBumpTexture2, &surface->heightMapTexture, &surface->occMapTexture, &surface->longGrassTexture, &surface->sandTexture, &surface->sandNormalMapTexture, &surface->snowTexture, &surface->snowNormalMapTexture}) {
    asset::assetManCloseData(texture->get());
  }
  for (const Ptr<db::dbTexture_s>* texture : {&surface->iceEarthHeightMap, &surface->iceEarthTexture, &surface->snowIceAlpha}) {
    if (*texture != nullptr) {
      asset::assetManCloseData(texture->get());
    }
  }
  garden::gardenMain_s* garden = surface->garden;
  surface->alive = 0;
  const diggablesurfaceSetupUnit_s* unit = GardenSetupUnit(garden);
  if (unit != nullptr && unit->perimeterCount != 0) {
    for (int32_t k = 0; k < unit->perimeterCount; ++k) {
      const diggablesurfacePerimeterSet_s& set = surface->perimeterSets[k];
      for (const Ptr<db::dbTexture_s>* texture : {&set.colour, &set.normalMap, &set.occlusionMap, &set.heightMap}) {
        if (*texture != nullptr) {
          asset::assetManCloseData(texture->get());
        }
      }
    }
  }
  if (surface->drinkSources != nullptr) {
    const uint32_t perSide = static_cast<uint32_t>(surface->maxNumAstarUnitsPerSide);
    const uint32_t cells = perSide * perSide;
    if (static_cast<int32_t>(cells) > 0) {
      for (uint32_t i = 0; i < cells; ++i) {
        if (surface->drinkSources[i] != nullptr) {
          scene::scenePinataFoodSourceRemove(surface->drinkSources[i]);
          surface->drinkSources[i] = nullptr;
        }
      }
    }
    gl::glMemFree(surface->drinkSources.get());
    surface->drinkSources = nullptr;
  }
  diggableSurfaceRenderRelease(surface);  // native: the draw data made from the buffers below
  render::renderReleaseVertexBuffer(surface->finVertexBuffers[0]);
  render::renderReleaseVertexBuffer(surface->finVertexBuffers[1]);
  render::renderReleaseIndexBuffer(surface->finIndexBufferX);
  render::renderReleaseIndexBuffer(surface->finIndexBufferZ);
  render::renderReleaseVertexBuffer(surface->patchVertexBuffer);
  for (uint32_t pair = 0; pair < 2; ++pair) {
    render::renderReleaseTexture(surface->fieldTextures[pair][0]);
    render::renderReleaseTexture(surface->fieldTextures[pair][1]);
  }
  render::renderReleaseVertexBuffer(surface->factorVertexBuffer);
  render::renderFreeIndexBufferOver(surface->factorIndexBuffer);
  meDiggableSurfaceNetClearList(surface);
  for (uint32_t n = 0; n < kSurfaceTags; ++n) {
    stats::statsManagerUnit_s* stats = surface->surfaceStats[n];
    if (stats != nullptr) {
      --stats->refCount;
    }
  }
  ds::dsList2Destruct(&surface->monitorList);  // inlined by the original
}
DETIP_NATIVE(sub_822FBD38, diggablesurfaceInstDestructor);

// diggableSurfaceBuildFinBuffers(surface): everything built from the fields at once: the hit triangles and vertices
// (full and half resolution) and the triangle area inverses, the long grass fin vertices of the current fin buffer with
// the water and grass counters, the whole surface marked changed, the fin quads, and the fields marked dirty. Retail
// quirks: numVerticesWithDriedGrass is counted but not cleared first (kept); a fin buffer that was already locked
// leaves the lock's out pointer null, and the original then writes the vertices from guest address 0 (here nothing is
// written).
void diggableSurfaceBuildFinBuffers(diggablesurfaceInst_s* surface) {
  diggablesurfaceFinVertex_s* vertex = nullptr;
  surface->numVerticesWithGrass = 0;
  surface->numVerticesShallowWater = 0;
  surface->numVerticesDeepWater = 0;
  BuildHitTriangles(surface->hitGridIndices, kQuads);
  BuildHitTriangles(surface->hitGridIndicesHalfResolution, kHalfQuads);
  BuildHitVertices(surface);
  diggablesurfaceHitsUpdateHalfResolutionHitVertices(surface, 0, 0, kVertices, kVertices);
  BuildTriangleAreaInverses(surface);
  diggableSurfaceLockVB(surface, surface->finIndex, &vertex);
  if (vertex != nullptr) {
    for (int32_t z = 0; z < kVertices; ++z) {
      const float perZ = static_cast<float>(z) * kPerVertex;
      for (int32_t x = 0; x < kVertices; ++x) {
        BuildFinVertex(surface, vertex, x, z, perZ);
        ++vertex;
      }
    }
  }
  diggableSurfaceUnlockVB(surface, surface->finIndex);  // inlined by the original
  diggablesurfaceInstClampVertexCoords(surface, 0, 0, kLastVertex, kLastVertex);
  uint16_t* alongX = render::renderLockIndexBuffer(surface->finIndexBufferX);
  uint16_t* alongZ = render::renderLockIndexBuffer(surface->finIndexBufferZ);
  BuildFinQuads(alongX, alongZ);
  render::renderUnlockIndexBuffer(surface->finIndexBufferX);
  render::renderUnlockIndexBuffer(surface->finIndexBufferZ);
  surface->fieldsDirty = 1;
}
DETIP_NATIVE(sub_822FD2A8, diggableSurfaceBuildFinBuffers);

// diggableSurfaceComputeTessFactors(surface, view, projection, camera, device): the tessellation factor pass: 256
// points (one per patch) through the memexport vertex shader, which writes four edge factors per patch into the factor
// buffer. c0 to c3 the transposed view times projection, c254 the camera position and 1, c255 the export stream
// constant made from the factor buffer's address (its third word from a frame word the original never sets, 0 here).
void diggableSurfaceComputeTessFactors(diggablesurfaceInst_s* surface, const ml::mlMtx44* view, const ml::mlMtx44* projection, const mlVec* camera, gpu::D3DDevice* device) {
  constexpr uint32_t kUnsetFrameWord = 0;
  const uint32_t address = surface->factorAddress;
  render::renderDeviceBeginExport(device, 0, surface->factorVertexBuffer, 0);
  const uint32_t physical = (((address >> 20) + 512) & 0x1000) + (address & 0x1FFFFFFCu);
  const uint32_t stream[4] = {(physical >> 2) | 0x40000000u, 0x4B000000u, (kUnsetFrameWord & 0xC0F8u) | 0x4B072602u, 0x4B000100u};
  ml::mlMtx44 matrix;
  d3dx::D3DXMatrixMultiply(&matrix, view, projection);
  d3dx::D3DXMatrixTranspose(&matrix, &matrix);
  render::renderDeviceSetVertexShaderConstantF(device, 0, &matrix.m[0][0], 4);
  render::renderDeviceSetVertexShaderConstantWords(device, kConstantExportStream, stream);
  render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kTerrainPatch));
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kTessFactorVertexShader));
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kTessFactorPixelShader));
  const float cameraConstant[4] = {camera->x, camera->y, camera->z, 1.0f};
  render::renderDeviceSetVertexShaderConstantF(device, kConstantCamera, cameraConstant, 1);
  render::renderDeviceSetStreamSource(device, 0, surface->patchVertexBuffer, 0, kPatchVertexStride);
  render::renderDeviceDrawVertices(device, kPrimitivePointList, 0, kPatchCount);
  render::renderDeviceEndExport(device, 0, surface->factorVertexBuffer, 0);
  render::renderDeviceSetStreamSource(device, 0, nullptr, 0, 0);
}
DETIP_NATIVE(sub_822FF600, diggableSurfaceComputeTessFactors);

// diggableSurfaceUploadFields(surface, rebuildPatches, unused, uploadTextures, anywhere, pair): the GPU copies of the
// fields brought up to date: the patch corners rebuilt when asked; with uploadTextures, the dirty rectangle encoded
// into texture pair `pair` (after copying the last upload's rectangle over from the other pair, when one is pending),
// that upload left pending for the other pair if anything changed, and the dirty rectangle reset to the whole grid
// (and unset). The third argument is never read.
void diggableSurfaceUploadFields(diggablesurfaceInst_s* surface, uint32_t rebuildPatches, [[maybe_unused]] uint32_t unused, uint32_t uploadTextures, uint32_t anywhere, uint32_t pair) {
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  if (rebuildPatches != 0) {
    BuildPatchCorners(surface);
  }
  if (uploadTextures == 0) {
    return;
  }
  diggablesurfaceLockedPair_s locked;
  diggableSurfaceLockBufferSurfaces(surface, pair, &locked);
  uint32_t bits[2] = {locked.bitsA, locked.bitsB};
  if (surface->pendingPair != pair && surface->pendingCopy != 0) {
    diggableSurfaceCopyUploadedRect(surface, bits, surface->pendingBits);
    surface->pendingCopy = 0;
  }
  EncodeDirtyRect(surface, render::renderLockedTexels(bits[0]), render::renderLockedTexels(bits[1]), anywhere);
  render::renderUnlockTexture(surface->fieldTextures[pair][1]);
  render::renderUnlockTexture(surface->fieldTextures[pair][0]);
  diggablesurfaceRect_s& rect = surface->dirtyRect;
  if (surface->fieldsDirty != 0 || surface->dirtyRectSet != 0) {
    surface->pendingPair = surface->fieldTexturePair;
    surface->pendingRect = rect;
    surface->pendingBits[0] = bits[0];
    surface->pendingBits[1] = bits[1];
    surface->pendingCopy = 1;
  }
  rect.minZ = 0;
  surface->dirtyRectSet = 0;
  rect.maxZ = kLastVertex;
  rect.minX = 0;
  rect.maxX = kLastVertex;
}
DETIP_NATIVE(sub_822FF7E0, diggableSurfaceUploadFields);

// The flag over a flagged pinata (+0x10BB54), which the pinata's juice places each tick.
diggablesurfaceFlagMarker_s* diggablesurfaceGetFlagMarker(diggablesurfaceInst_s* surface) {
  return &surface->flagMarker;
}

}  // namespace detip::native::diggablesurface
