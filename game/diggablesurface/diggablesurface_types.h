#pragma once

// diggablesurface, the garden's ground, native (stage 2): the structs the stage 1 diggable surface files reach by
// offset (stage 1 game/diggablesurface, their offsets gathered in diggablesurface_fields.h, _life.h, _brush.h,
// _query.h, _hits.h and _net.h), on host types.
//
// The ground is a grid of 129 by 129 vertices over `width` world units, centred on the origin. Every field is one value
// per vertex, vertex x * 129 + z (x along world X); vertex (0, 0) sits at world (-width / 2, -width / 2) and a vertex
// is width / 128 from the next. The hit vertices and the long grass fin vertices run the other way round, vertex z *
// 129 + x.
//
// Same field order as the guest, little endian, every guest address a Ptr (native_ptr.h), so in 32 bit pointer mode the
// sizes and offsets are the guest's (checked below). Names follow the beta PDB where it has one and the stage 1 headers
// otherwise. The GPU resources (field textures, fin and patch vertex buffers, index buffers) are opaque handles of the
// GPU layer and the locked texels GPU addresses; the fin vertex data a lock hands out is host memory in the arena here,
// in host order.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::db {

struct dbTexture_s;  // an opened texture asset

}  // namespace detip::native::db

namespace detip::native::garden {

struct gardenMain_s;  // gardenMainWorkspace_s, the garden the surface belongs to

}  // namespace detip::native::garden

namespace detip::native::gpu {

struct D3DIndexBuffer;   // an index buffer of the GPU layer
struct D3DTexture;       // a texture of the GPU layer
struct D3DVertexBuffer;  // a vertex buffer of the GPU layer

}  // namespace detip::native::gpu

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food source of the pinata garden (104 bytes in the guest)

}  // namespace detip::native::scene

namespace detip::native::diggablesurface {

using ml::mlVec;

// The grid.
inline constexpr int32_t kVertices = 129;     // vertices along a side
inline constexpr int32_t kLastVertex = 128;   // the last vertex along a side
inline constexpr int32_t kQuads = 128;        // quads along a side
inline constexpr int32_t kHalfVertices = 65;  // half resolution hit vertices along a side
inline constexpr int32_t kHalfQuads = 64;     // half resolution hit quads along a side
inline constexpr uint32_t kGridVertices = 129 * 129;
inline constexpr uint32_t kHalfGridVertices = 65 * 65;
inline constexpr uint32_t kSnowAreaCells = 8;  // the snow area field is 8 by 8 cells
inline constexpr uint32_t kPerimeterSets = 16;
inline constexpr uint32_t kPatches = 16;
inline constexpr uint32_t kSurfaceTags = 14;  // the surface tags soil (664) to hard soil (677)

// The surface tags (supportPinataTag_e, retail numbering). What every surface type query returns.
inline constexpr uint32_t kSurfaceSoil = 664;          // bare ground: nothing else applies
inline constexpr uint32_t kSurfaceSand = 665;          // sandField above 0
inline constexpr uint32_t kSurfaceSnow = 666;          // snowField above 0
inline constexpr uint32_t kSurfaceGrass = 667;         // grassLengthField above 0 on ground that is not dried
inline constexpr uint32_t kSurfaceMud = 668;           // mudField above 0.4
inline constexpr uint32_t kSurfaceLongGrass = 669;     // longGrassLengthField above 0
inline constexpr uint32_t kSurfaceShallowWater = 674;  // height at or below -2.95, above -7.95
inline constexpr uint32_t kSurfaceDeepWater = 675;     // height at or below -7.95
inline constexpr uint32_t kSurfacePlants = 676;        // plantField not 0
inline constexpr uint32_t kSurfaceHardSoil = 677;      // driedGroundField above 0

// A perimeter target texture set: the textures of one perimeter mesh of the garden setup unit.
struct diggablesurfacePerimeterSet_s {
  Ptr<db::dbTexture_s> colour;
  Ptr<db::dbTexture_s> normalMap;
  Ptr<db::dbTexture_s> occlusionMap;
  Ptr<db::dbTexture_s> heightMap;
};

// diggableSurfaceField_s: the fields, the block diggableSurfaceFieldSerialise saves (the exclusion field is not saved).
struct diggableSurfaceField_s {
  float heightField[kGridVertices];           // world units; drawn clamped to [-31, 41]
  float grassLengthField[kGridVertices];      // 0 to 1.001: short grass
  float longGrassLengthField[kGridVertices];  // 0 to 1.001: long grass (the fins)
  float driedGroundField[kGridVertices];      // 0 to 1: dried soil, no grass grows on it
  float mudField[kGridVertices];              // 0 to 1, made by diggableSurfaceGenerateMud from deep holes
  float sandField[kGridVertices];             // 0 to 1
  float snowField[kGridVertices];             // 0 to 1
  uint32_t snowAreaField[kSnowAreaCells * kSnowAreaCells];  // by cellX * 8 + cellZ: 1 where most of the cell is snow
  uint32_t plantField[kGridVertices];         // how many plants stand on each vertex
  uint32_t exclusionField[kGridVertices];     // how many exclusion volumes cover each vertex
};

// A long grass fin vertex (24 bytes, vertex z * 129 + x, double buffered).
struct diggablesurfaceFinVertex_s {
  mlVec position;        // world x, the clamped height, world z
  uint32_t normal;       // the compressed normal (diggablesurfaceInstCalculateCompressedNBT)
  uint8_t dried;         // driedGroundField * 255
  uint8_t longGrass;     // longGrassLengthField * 255
  uint8_t unknown_12;
  uint8_t brightness;    // a random 0.7 to 1 * 255, set by Init
  uint16_t texCoord[2];  // float16 x / 128 and z / 128
};

// A rectangle of vertex coordinates, inclusive.
struct diggablesurfaceRect_s {
  int32_t minX;
  int32_t minZ;
  int32_t maxX;
  int32_t maxZ;
};

// A hit triangle: three vertex indices into its hit mesh. A quad's two triangles are (x, z) (x + 1, z + 1) (x + 1, z)
// and (x, z) (x, z + 1) (x + 1, z + 1).
struct diggablesurfaceHitTriangle_s {
  uint16_t corner[3];
};

// The net units: received changes waiting for diggablesurfaceNetTick. The surface's list head is a bare link; a unit
// starts with one, so a unit's prev can be the head.
struct diggablesurfaceNetLink_s {
  Ptr<diggablesurfaceNetLink_s> prev;
  Ptr<diggablesurfaceNetLink_s> next;
};

// diggablesurfaceNetCell_s.kind: which layer field the cell's value goes to; every other layer is cleared.
enum diggablesurfaceNetKind_e : uint32_t {
  diggablesurfaceNetKind_Bare = 0,
  diggablesurfaceNetKind_Grass = 1,
  diggablesurfaceNetKind_Dried = 2,
  diggablesurfaceNetKind_LongGrass = 3,          // only the tick knows it: nothing sends it
  diggablesurfaceNetKind_GrassAndLongGrass = 4,  // the unpack turns grass with long grass into this
  diggablesurfaceNetKind_Snow = 5,
  diggablesurfaceNetKind_Sand = 6,
};

// diggablesurfaceNetUnit_s.type.
enum diggablesurfaceNetUnitType_e : uint32_t {
  diggablesurfaceNetUnitType_Row = 0,
  diggablesurfaceNetUnitType_Dig = 1,    // only the tick knows it: no retail code queues one
  diggablesurfaceNetUnitType_Grass = 2,  // only the tick knows it: no retail code queues one
};

// One cell of a row unit.
struct diggablesurfaceNetCell_s {
  uint32_t kind;  // diggablesurfaceNetKind_e
  float value;    // the layer value of the kind
  float value2;   // the long grass length, for kinds 3 and 4
  float height;
  uint32_t plant;  // the plant field word
};

// A row unit's payload: one row of the ground.
struct diggablesurfaceNetRow_s {
  uint32_t row;
  diggablesurfaceNetCell_s cells[kVertices];
};

// A dig unit's payload: the brush as diggablesurfaceDigApplyRemoteBrush takes it.
struct diggablesurfaceNetDig_s {
  float x;
  float z;
  float radius;
  float height;
  float depth;
  uint32_t mode;
  uint32_t smooth;
  uint32_t flag;
};

// A grass unit's payload: the brush as meApplyGrassBrush takes it.
struct diggablesurfaceNetGrass_s {
  float x;
  float z;
  float radius;
  uint32_t mode;
};

// A net unit (2596 bytes, the word at 0x82BD9E3C).
struct diggablesurfaceNetUnit_s {
  diggablesurfaceNetLink_s link;
  uint32_t type;  // diggablesurfaceNetUnitType_e
  union {
    diggablesurfaceNetRow_s row;
    diggablesurfaceNetDig_s dig;
    diggablesurfaceNetGrass_s grass;
  };
};

// diggablesurfaceFlagMarker_s: where the flag over a flagged pinata stands (44 bytes on the guest, at +0x10BB54 of the
// surface), as the pinata's juice writes it each tick (pinatajuice_inst.cpp).
struct diggablesurfaceFlagMarker_s {
  ml::mlVec pos;              // +0x00 raised to the flag's height
  ml::mlVec groundPos;        // +0x0C
  ml::mlVec direction;        // +0x18
  float radius;               // +0x24
  Ptr<db::dbTexture_s> icon;  // +0x28
};

// diggablesurfaceInst_s (1096580 bytes, the size diggableSurfaceStateSerialise gives the stream).
struct diggablesurfaceInst_s {
  Ptr<garden::gardenMain_s> garden;              // +0x000000
  float width;                                   // +0x000004 the garden's max width in world units
  Ptr<db::dbTexture_s> floorTexture;             // +0x000008 textureAid
  Ptr<db::dbTexture_s> layerTexture;             // +0x00000C layerAid, the height colour ramp
  Ptr<db::dbTexture_s> grassFurTexture;          // +0x000010
  Ptr<db::dbTexture_s> grassTexture;             // +0x000014
  Ptr<db::dbTexture_s> grassTipTexture;          // +0x000018
  Ptr<db::dbTexture_s> normalMapTexture;         // +0x00001C
  Ptr<db::dbTexture_s> waterBumpTexture1;        // +0x000020
  Ptr<db::dbTexture_s> waterBumpTexture2;        // +0x000024
  Ptr<db::dbTexture_s> heightMapTexture;         // +0x000028
  Ptr<db::dbTexture_s> occMapTexture;            // +0x00002C
  Ptr<db::dbTexture_s> longGrassTexture;         // +0x000030
  Ptr<db::dbTexture_s> patchTextures[kPatches];  // +0x000034 per long grass patch: its perimeter set's colour
  Ptr<db::dbTexture_s> sandTexture;              // +0x000074
  Ptr<db::dbTexture_s> sandNormalMapTexture;     // +0x000078
  Ptr<db::dbTexture_s> snowTexture;              // +0x00007C
  Ptr<db::dbTexture_s> snowNormalMapTexture;     // +0x000080
  uint32_t iceEnable;                            // +0x000084
  uint32_t alive;                                // +0x000088 1 from Init to the destructor
  Ptr<db::dbTexture_s> iceEarthTexture;          // +0x00008C
  Ptr<db::dbTexture_s> iceEarthHeightMap;        // +0x000090
  Ptr<db::dbTexture_s> snowIceAlpha;             // +0x000094
  float iceColour[3];                            // +0x000098 0 to 255
  float iceParamsA[2];                           // +0x0000A4
  float iceParamsB[7];                           // +0x0000AC
  float iceParamsC[2];                           // +0x0000C8
  float waterParams[3];                          // +0x0000D0
  uint32_t rainToSnowEnable;                     // +0x0000DC
  uint32_t snowAreaFieldDirty;                   // +0x0000E0 the snow area field needs rebuilding from the snow field
  float lastSnowIntensity;                       // +0x0000E4 the snow render level last sent to the weather
  uint8_t driedTint[3];                          // +0x0000E8
  uint8_t unknown_0000EB;
  diggablesurfacePerimeterSet_s perimeterSets[kPerimeterSets];  // +0x0000EC
  uint32_t perimeterSetCount;                    // +0x0001EC
  int32_t patchPerimeterSet[kPatches];           // +0x0001F0 per long grass patch: its perimeter set, -1 for none
  diggableSurfaceField_s field;                  // +0x000230
  Ptr<gpu::D3DVertexBuffer> patchVertexBuffer;   // +0x092754 256 patches of four FLOAT16_2 corners
  Ptr<gpu::D3DTexture> fieldTextures[2][2];      // +0x092758 per pair: A (height, dried, grass, mud), B (sand, snow)
  uint32_t fieldTexturePair;                     // +0x092768 the pair drawn this frame (0 or 1)
  Ptr<gpu::D3DVertexBuffer> factorVertexBuffer;  // +0x09276C the tessellation factors (memexport target)
  Ptr<gpu::D3DIndexBuffer> factorIndexBuffer;    // +0x092770 an index buffer header over the same memory
  uint32_t factorAddress;                        // +0x092774 the factor buffer's GPU address
  uint32_t fieldsDirty;                          // +0x092778 the fields changed: upload the dirty rectangle
  diggablesurfaceRect_s dirtyRect;               // +0x09277C the attribute texture's dirty rectangle
  uint32_t dirtyRectSet;                         // +0x09278C
  uint32_t pendingCopy;                          // +0x092790 a rectangle uploaded to one pair still has to reach the other
  diggablesurfaceRect_s pendingRect;             // +0x092794 the rectangle the last upload wrote
  uint32_t pendingBits[2];                       // +0x0927A4 the GPU addresses of the locked texels of that pair: A, B
  uint32_t pendingPair;                          // +0x0927AC that pair, -1 for none
  Ptr<gpu::D3DVertexBuffer> finVertexBuffers[2];  // +0x0927B0 the long grass fins, double buffered
  Ptr<gpu::D3DIndexBuffer> finIndexBufferX;      // +0x0927B8 fins along X
  Ptr<gpu::D3DIndexBuffer> finIndexBufferZ;      // +0x0927BC fins along Z
  uint32_t finIndex;                             // +0x0927C0 the fin vertex buffer in use (0 or 1)
  uint32_t vertexBoxSet;                         // +0x0927C4
  Ptr<diggablesurfaceFinVertex_s> finLockedData[2];  // +0x0927C8 per fin vertex buffer, its data while locked
  uint32_t finLocked[2];                         // +0x0927D0 per fin vertex buffer, whether it is locked
  diggablesurfaceRect_s vertexBox;               // +0x0927D8 the changed fin vertex box
  diggablesurfaceHitTriangle_s hitGridIndices[kQuads * kQuads][2];                      // +0x0927E8 quad x * 128 + z
  mlVec hitGridVertices[kGridVertices];                                                  // +0x0C27E8 vertex z * 129 + x
  diggablesurfaceHitTriangle_s hitGridIndicesHalfResolution[kHalfQuads * kHalfQuads][2];  // +0x0F33F4 quad x * 64 + z
  mlVec hitGridVerticesHalfResolution[kHalfGridVertices];                                // +0x0FF3F4 vertex z * 65 + x
  float baryRecipDenomLambda1[2];                // +0x10BA00 1 over each quad triangle's barycentric denominator
  float baryRecipDenomLambda2[2];                // +0x10BA08 the same, negated
  uint32_t numVerticesWithGrass;                 // +0x10BA10
  uint32_t numVerticesWithDriedGrass;            // +0x10BA14 of those, the ones on dried ground
  uint32_t numVerticesShallowWater;              // +0x10BA18
  uint32_t numVerticesDeepWater;                 // +0x10BA1C
  uint32_t numVerticesPlant;                     // +0x10BA20 the vertices with at least one plant
  float whiteLineDistanceFromCentre;             // +0x10BA24
  float whiteLineThickness;                      // +0x10BA28
  float waterLevels[3];                          // +0x10BA2C
  diggablesurfaceNetLink_s netUnits;             // +0x10BA38 the head of the net units
  Ptr<stats::statsManagerUnit_s> surfaceStats[kSurfaceTags];  // +0x10BA40 the stats of tags 664 to 677
  uint32_t haveGeneratedEnvCubemap;              // +0x10BA78
  uint32_t tagCounts[kSurfaceTags];              // +0x10BA7C tagCountCache.usableGarden: vertices per surface tag, soil first
  uint32_t tagCountCacheInvalid;                 // +0x10BAB4 meTickTagCountCache counts again when set
  int32_t maxNumAstarUnitsPerSide;               // +0x10BAB8 the width over 16: drink source cells per side
  Ptr<Ptr<scene::scenePinataFoodSource_s>> drinkSources;  // +0x10BABC a source per drink cell, row major
  ds::dsList2_s monitorList;                     // +0x10BAC0 the monitored avatars, 4 byte blocks
  char dryGrassModelFilter[128];                 // +0x10BAD4
  diggablesurfaceFlagMarker_s flagMarker;       // +0x10BB54
  uint32_t projectedTextureEnable;               // +0x10BB80
};

// diggableSurfaceParamsIce_s: the ice textures of the ground's setup. An asset id is an assetId_s (8 bytes).
struct diggableSurfaceParamsIce_s {
  uint8_t iceEarthTexture[8];
  uint8_t iceEarthHeightMapTexture[8];
  uint8_t iceSnowAlphaTexture[8];
  uint8_t unknown_18[56];  // not saved (the ice enable and colours, per the life batch)
};

// diggableSurfaceParams_s (pinatabgInst_s +3256, 0x1C8 bytes): the ground's setup, what diggableSurfaceParamsSerialise
// saves: fifteen texture asset ids, two filter strings and the ice.
struct diggableSurfaceParams_s {
  uint8_t textureAid[8];
  uint8_t layerAid[8];
  uint8_t grassFurAid[8];
  uint8_t grassTextureAid[8];
  uint8_t normalMapAid[8];
  uint8_t waterBumpTexture1Aid[8];
  uint8_t waterBumpTexture2Aid[8];
  uint8_t heightMapAid[8];
  uint8_t occMapAid[8];
  uint8_t grassTipTextureAid[8];
  uint8_t longGrassTextureAid[8];
  uint8_t sandTextureAid[8];
  uint8_t sandNormalMapAid[8];
  uint8_t snowTextureAid[8];
  uint8_t snowNormalMapAid[8];
  char dryGrassModelFilter[128];
  char secondaryTargetFilters[128];
  diggableSurfaceParamsIce_s ice;
};

static_assert(sizeof(diggableSurfaceParamsIce_s) == 80 && sizeof(diggableSurfaceParams_s) == 0x1C8 && offsetof(diggableSurfaceParams_s, ice) == 0x178);
static_assert(sizeof(diggablesurfaceFinVertex_s) == 24 && sizeof(diggablesurfaceRect_s) == 16 && sizeof(diggablesurfaceHitTriangle_s) == 6 && sizeof(diggablesurfaceNetCell_s) == 20);
static_assert(sizeof(diggableSurfaceField_s) == 0x92524 && offsetof(diggableSurfaceField_s, snowAreaField) == 465948 && offsetof(diggableSurfaceField_s, plantField) == 466204);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(diggablesurfacePerimeterSet_s) == 16 && sizeof(diggablesurfaceNetLink_s) == 8 && sizeof(diggablesurfaceNetUnit_s) == 2596);
static_assert(sizeof(diggablesurfaceInst_s) == 1096580);
static_assert(sizeof(diggablesurfaceFlagMarker_s) == 44 && offsetof(diggablesurfaceInst_s, flagMarker) == 0x10BB54);
static_assert(offsetof(diggablesurfaceInst_s, perimeterSets) == 236 && offsetof(diggablesurfaceInst_s, field) == 560 && offsetof(diggablesurfaceInst_s, patchVertexBuffer) == 599892);
static_assert(offsetof(diggablesurfaceInst_s, dirtyRect) == 599932 && offsetof(diggablesurfaceInst_s, pendingPair) == 599980 && offsetof(diggablesurfaceInst_s, finIndex) == 600000);
static_assert(offsetof(diggablesurfaceInst_s, hitGridIndices) == 600040 && offsetof(diggablesurfaceInst_s, hitGridVertices) == 796648 && offsetof(diggablesurfaceInst_s, hitGridIndicesHalfResolution) == 996340);
static_assert(offsetof(diggablesurfaceInst_s, hitGridVerticesHalfResolution) == 1045492 && offsetof(diggablesurfaceInst_s, numVerticesWithGrass) == 1096208 && offsetof(diggablesurfaceInst_s, netUnits) == 1096248);
static_assert(offsetof(diggablesurfaceInst_s, tagCounts) == 1096316 && offsetof(diggablesurfaceInst_s, monitorList) == 1096384 && offsetof(diggablesurfaceInst_s, dryGrassModelFilter) == 1096404);
#endif

}  // namespace detip::native::diggablesurface
