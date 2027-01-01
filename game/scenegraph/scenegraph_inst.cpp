// scenegraph_inst, native: a scene graph model instance's own state: its texture mappings found by name, its solid
// colour, its bits (the movable parts a model's draw nodes hang off: their position, centre, rotation and scale, and
// the joint matrix each builds), its colour displacement blends, the blend shape sort, and culling an instance's tree
// against a frustum. The constructor lays the instance's tables out in one allocation from its scene graph, and the
// destructor releases its fur tip buffers and frees it. The serialisers save an instance's state; its bits go as one
// block of the guest's memory, laid out big endian here.
//
// Making the fur tip buffers and resetting the device are the renderer's (scenegraph_pending.h).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_draw_nodes.h"
#include "game/draw/draw_device_pending.h"
#include "game/render/render_resources.h"
#include "game/scenegraph/scenegraph_pending.h"
#include "game/serialise/serialise.h"
#include "lib/crt/crt.h"
#include "lib/intersect/intersect.h"
#include "lib/maths/mtx44.h"
#include "ml/ml_mtx.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scenegraph {

namespace {

constexpr float kFarLodDistance = 7900.0f;  // 0x82161884, the distance a culled tree picks its LODs at

constexpr uint32_t kDefaultSolidColour = 0xFFFFFFFFu;      // 0x820E8FF8, white
constexpr uint32_t kDefaultAmbientOverride = 0x000000FFu;  // 0x820E8FFC

}  // namespace

// scenegraphInstGetTextureMappingIndex(inst, name): the index of the instance's texture mapping of that name (in any
// case), -1 for none.
int32_t scenegraphInstGetTextureMappingIndex(const scenegraphInst_s* inst, const char* name) {
  const int32_t count = inst->textureTableSize;
  if (!(count > 0)) {
    return -1;
  }
  const scenegraphInstTextureTable_s* mappings = inst->textureTable;
  for (int32_t i = 0; i < count; ++i) {
    if (gl::glStringCompareI(name, mappings[i].name) == 0) {
      return i;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_82279FA0, scenegraphInstGetTextureMappingIndex);

// scenegraphInstGetSolidColour(inst): the instance's solid colour, white without one.
uint32_t scenegraphInstGetSolidColour(const scenegraphInst_s* inst) {
  if (inst->solidColourEnabled != 0) {
    return inst->solidColour;
  }
  return kDefaultSolidColour;
}
DETIP_NATIVE(sub_8227A020, scenegraphInstGetSolidColour);

// scenegraphInstGetBitPositionWorldSpace(inst, bit, mtx, out): the bit's position, through mtx when there is one.
void scenegraphInstGetBitPositionWorldSpace(const scenegraphInst_s* inst, int32_t bit, const mlMtx44* mtx, mlVec* out) {
  const mlVec& position = inst->bitParams[bit].positionMS;
  if (mtx == nullptr) {
    *out = position;
    return;
  }
  *out = TransformPoint(position, *mtx);
}
DETIP_NATIVE(sub_8227A040, scenegraphInstGetBitPositionWorldSpace);

// scenegraphInstSetBitPositionWorldSpace(inst, bit, mtx, position): the bit's position set to position, through mtx
// when there is one.
void scenegraphInstSetBitPositionWorldSpace(scenegraphInst_s* inst, int32_t bit, const mlMtx44* mtx, const mlVec* position) {
  mlVec& target = inst->bitParams[bit].positionMS;
  if (mtx == nullptr) {
    target = *position;
    return;
  }
  target = TransformPoint(*position, *mtx);
}
DETIP_NATIVE(sub_8227A198, scenegraphInstSetBitPositionWorldSpace);

// scenegraphInstGetTotalColourDisplacementBlendValue(inst): the sum of the instance's colour displacement blends, in
// order (the original adds them four at a time, which sums them in the same order).
float scenegraphInstGetTotalColourDisplacementBlendValue(const scenegraphInst_s* inst) {
  float total = 0.0f;
  const int32_t count = inst->colourDisplacementTableSize;
  const scenegraphInstColourDisplacement_s* displacements = inst->colourDisplacementTable;
  for (int32_t i = 0; i < count; ++i) {
    total += displacements[i].blend;
  }
  return total;
}
DETIP_NATIVE(sub_8227A108, scenegraphInstGetTotalColourDisplacementBlendValue);

// scenegraphInstUpdateBit(inst, bit, matrices): the bit's joint matrix (in matrices, at the joint the bit maps to)
// built: its scale and rotation about its centre, then moved to its position.
void scenegraphInstUpdateBit(scenegraphInst_s* inst, int32_t bit, mlMtx44* matrices) {
  const scenegraphInstBitParams_s& params = inst->bitParams[bit];
  mlMtx44 scaleRotate;
  mlMtx44 fromCentre;
  mlMtx44 toPosition;
  ml::mlMtxScaleEulerTranslate(&scaleRotate, params.scale, params.scale, params.scale, params.pyr.p, params.pyr.y, params.pyr.r, 0.0f, 0.0f, 0.0f);
  ml::mlMtxTrans(&fromCentre, -params.centreMS.x, -params.centreMS.y, -params.centreMS.z);
  ml::mlMtxTrans(&toPosition, params.positionMS.x, params.positionMS.y, params.positionMS.z);
  mlMtx44* target = &matrices[params.mappedJoint];
  maths::mtx44Concat(&scaleRotate, &fromCentre, target);
  maths::mtx44Concat(&toPosition, target, target);
}
DETIP_NATIVE(sub_82279B28, scenegraphInstUpdateBit);

// meBlendShapeQsortComparison(a, b): blend shape targets ordered by the size of their weight, largest first.
int32_t meBlendShapeQsortComparison(const void* a, const void* b) {
  const float weightA = std::fabs(static_cast<const scenegraphInstBlendShapeUnitElement_s*>(a)->weight);
  const float weightB = std::fabs(static_cast<const scenegraphInstBlendShapeUnitElement_s*>(b)->weight);
  if (weightA > weightB) {
    return -1;
  }
  if (weightA < weightB) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_8227AC08, meBlendShapeQsortComparison);

// scenegraphInstCullAndEnable(node, inst, switches, frustum): a tree whose bounds the frustum may see (or with no
// frustum) has its visible nodes enabled; a culled one just picks its LOD nodes' levels at the far distance.
void scenegraphInstCullAndEnable(ndVisGroupAABB_s* node, scenegraphInst_s* inst, const uint8_t* switches, const mlFrustum_s* frustum) {
  uint8_t inside = 0;
  if (frustum == nullptr || intersect::intrStaticFrustumAABBInexact(frustum, &node->boundsMin, &node->boundsMax, &inside) != 0) {
    scenegraphInstEnableVisibleNodes(&node->grp, inst, switches);
    return;
  }
  const Ptr<ndGroup_s>* nodes = inst->nodeArray;
  for (uint32_t i = 0; i < node->grp.targetNodeIdListSize; ++i) {
    scenegraphInstSelectNodeLOD(nodes[node->grp.targetNodeIdList[i]], inst, kFarLodDistance);
  }
}
DETIP_NATIVE(sub_8227AC48, scenegraphInstCullAndEnable);

namespace {

// The bytes of each part of an instance's allocation: a draw node's four tables (its node, its enable word, its LOD
// and its two fur tip buffers), a draw node's user pointer offset, and the rest by their structures.
constexpr uint32_t kNodeTableBytes = sizeof(Ptr<ndGroup_s>) + sizeof(int32_t) + sizeof(scenegraphInstLODUnit_s) + 2 * sizeof(Ptr<gpu::D3DVertexBuffer>);
constexpr uint32_t kNodeOffsetBytes = sizeof(uint32_t);
constexpr uint32_t kBlendShapeUnitBytes = sizeof(scenegraphInstBlendShapeUnit_s);
constexpr uint32_t kBlendShapeElementBytes = sizeof(scenegraphInstBlendShapeUnitElement_s);
constexpr uint32_t kColourDisplacementBytes = sizeof(scenegraphInstColourDisplacement_s);
constexpr uint32_t kBitBytes = sizeof(scenegraphInstBitParams_s);
constexpr uint32_t kMappingBytes = sizeof(scenegraphInstTextureTable_s);

// Native only: each table of the allocation starts on kTableAlignment, and the allocation has room for that. The guest's
// tables hold 4 byte words only, so it packs them one after another; natively they hold pointers and vectors, and a
// table after an odd count of words or after the strings would put them off their alignment.
constexpr uint32_t kTableAlignment = 16;
constexpr uint32_t kTableCount = 8;
constexpr uint32_t kTablePaddingBytes = kTableAlignment * kTableCount;

uint8_t* AlignTable(uint8_t* cursor) {
  return reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(cursor) + kTableAlignment - 1) & ~uintptr_t{kTableAlignment - 1});
}

// The pixel shader constant semantics whose registers an instance keeps: parallax scale bias, perturbation scale and
// grayscale solid cutoff.
constexpr int32_t kSemanticParallaxScaleBias = 21;
constexpr int32_t kSemanticPerturbationScale = 33;
constexpr int32_t kSemanticGrayscaleSolidCutoff = 37;
constexpr int32_t kNoRegister = -1;

// The draw modes' technique names (scenegraphDrawModeTechniqueNames, 0x82BF7910).
constexpr const char* kDrawModeTechniqueNames[kDrawModeCount] = {
    "default", "defaultwithshadowmapping", "defaultwithdualshadowmapping", "defaultwithtwopointlights", "defaultwithcubeshadowmappingandtwopointlights",
    "defaultwithspotlightshadowmapping", "defaultwithdualspotlightshadowmapping", "projection", "solid", "shadowmappingdepthpass", "furphysicsprepass",
};

// The colour displacements a constructor looks for by name: two hidden from the base fur gain, the default and the
// special ability's.
constexpr const char* kDisplacementSick = "sick";                     // 0x82123224
constexpr const char* kDisplacementNonerez = "nonerez";               // 0x8212322C
constexpr const char* kDisplacementDefault = "default";               // 0x82115BCC
constexpr const char* kDisplacementSpecialAbility = "SpecialAbility";  // 0x82123234

// The fur physics buffer description's constant words.
constexpr uint32_t kFurDescPassMask = 16;
constexpr uint32_t kFurDescFourthWord = 1;

// A colour index not picked yet.
constexpr uint8_t kNoColourIndex = 0xFF;

// strlen, as the original inlines it.
uint32_t StringLength(const char* text) {
  return static_cast<uint32_t>(std::strlen(text));
}

// strncpy_s of text into destination, given the string's own length.
void PlaceString(char* destination, const char* text) {
  const uint32_t length = StringLength(text);
  libcmt::strncpy_s(destination, length + 1, text, length);
}

// The bytes of a table of count entries of entryBytes each, with the strings nameOf gives included (a null name has
// none when skipNull is set; the texture mappings' names are never null, and the original does not test them).
template <typename NameOf>
uint32_t TableWithStrings(uint32_t count, uint32_t entryBytes, bool skipNull, NameOf nameOf) {
  if (count == 0) {
    return 0;
  }
  uint32_t bytes = count * entryBytes;
  if (static_cast<int32_t>(count) > 0) {
    for (uint32_t i = 0; i != count; ++i) {
      const char* text = nameOf(i);
      if (skipNull && text == nullptr) {
        continue;
      }
      bytes = (StringLength(text) + bytes) + 1;
    }
  }
  return bytes;
}

// The register of the scene graph's first pixel shader constant of the semantic, -1 for none.
int32_t ParameterRegister(const dbScenegraph_s* sg, int32_t semantic) {
  const int32_t count = sg->customPsConstListSize;
  if (count > 0) {
    const dbCustomShaderConst_s* constants = sg->customPsConstList;
    for (int32_t i = 0; i < count; ++i) {
      if (constants[i].semantic == semantic) {
        return constants[i].reg;
      }
    }
  }
  return kNoRegister;
}

// Every field the constructor clears or starts, in the original's order. The tick of the last blend shape sort and the
// allocation are left as they are.
void ClearInst(scenegraphInst_s* inst, const dbScenegraph_s* sg) {
  inst->specialAbilityColourIndex = kNoColourIndex;
  inst->curVariantColourIndex = kNoColourIndex;
  inst->textureBlendVal = 0.0f;
  inst->sg = sg;
  inst->solidColour = kDefaultSolidColour;
  inst->grayscaleRemappingValue = 0.0f;
  inst->lodDistanceOverride = 0.0f;
  inst->posePtr = nullptr;
  inst->vsConstBase = 0;
  inst->solidColourEnabled = 0;
  inst->useOpaqueDithering = 0;
  inst->ambientOverride = kDefaultAmbientOverride;
  inst->isExploding = 0;
  inst->nodeArray = nullptr;
  inst->visArray = nullptr;
  inst->dynamicVertexBufferNodeOffsetArray = nullptr;
  inst->dynamicVertexBuffer[0] = nullptr;
  inst->dynamicVertexBuffer[1] = nullptr;
  inst->nodeCount = 0;
  inst->blendShapeArray = nullptr;
  inst->blendShapeArraySize = 0;
  inst->textureTable = nullptr;
  inst->textureTableSize = 0;
  inst->numJoints = 0;
  inst->bitParams = nullptr;
  inst->bitParamsSize = 0;
  inst->numExtendedJoints = 0;
  inst->colourDisplacementTable = nullptr;
  inst->colourDisplacementTableSize = 0;
  inst->parallaxScaleAndBiasPSConst = 0;
  inst->perturbationScalePSConst = 0;
  inst->grayScaleSolidCutoffPSConst = 0;
  inst->lodUnitArray = nullptr;
  inst->curVertexBufferExportTargetIdx = 0;
  inst->curVertexBufferExportSourceIdx = 1;
  inst->tickOfLastExportUpdate = 0;
  inst->exportVertexBufferArray[0] = nullptr;
  inst->exportVertexBufferArray[1] = nullptr;
  inst->useLodDistanceOverride = 0;
  inst->enableReflectedColour = 1;
  inst->defaultColourIndex = 0;
  inst->isAmbientOverrideEnabled = 0;
  inst->disableDesaturation = 0;
  for (float& weight : inst->blendShapeWeights) {
    weight = 0.0f;
  }
}

// The colour displacements: the name copied in, the blend at 0; sick and nonerez flagged as needing the base fur gain,
// default and SpecialAbility remembered by index. The first one's blend is 1.
void PlaceDisplacements(scenegraphInst_s* inst, const dbScenegraph_s* sg) {
  if (inst->colourDisplacementTableSize > 0) {
    for (int32_t i = 0; i < inst->colourDisplacementTableSize; ++i) {
      scenegraphInstColourDisplacement_s& displacement = inst->colourDisplacementTable[i];
      displacement.blend = 0.0f;
      libcmt::strncpy_s(displacement.name, kColourDisplacementNameSize, sg->colourDisplacementNameMapping[i], kColourDisplacementNameSize - 1);
      if (gl::glStringCompare(displacement.name, kDisplacementSick) == 0 || gl::glStringCompare(displacement.name, kDisplacementNonerez) == 0) {
        displacement.doesTargetRequireBaseFurGain = 1;
        continue;
      }
      if (gl::glStringCompare(displacement.name, kDisplacementDefault) == 0) {
        inst->defaultColourIndex = static_cast<uint8_t>(i);
      }
      if (gl::glStringCompare(displacement.name, kDisplacementSpecialAbility) == 0) {
        inst->specialAbilityColourIndex = static_cast<uint8_t>(i);
      }
      displacement.doesTargetRequireBaseFurGain = 0;
    }
  }
  inst->colourDisplacementTable[0].blend = 1.0f;
}

// The bits from the scene graph's bit units: velocity and rotation cleared, the unit's position as the position and
// the centre, its pivot, scale 1, its joints, and its name copied into the allocation at cursor.
uint8_t* PlaceBits(scenegraphInst_s* inst, const dbScenegraph_s* sg, uint8_t* cursor) {
  for (int32_t i = 0; i < inst->bitParamsSize; ++i) {
    scenegraphInstBitParams_s& bit = inst->bitParams[i];
    const dbBitUnit_s& unit = sg->bitUnitList[i];
    bit.velocity = {0.0f, 0.0f, 0.0f};
    bit.pyr = {0.0f, 0.0f, 0.0f};
    bit.positionMS = unit.position;
    bit.centreMS = unit.position;
    bit.pivotMS = unit.pivot;
    bit.scale = 1.0f;
    bit.mappedJoint = unit.mappedJoint;
    bit.originalJoint = unit.originalJoint;
    bit.isAtRest = 0;
    const char* name = unit.identifier;
    if (name == nullptr) {
      bit.identifier = nullptr;
      continue;
    }
    bit.identifier = reinterpret_cast<char*>(cursor);
    cursor += StringLength(name) + 1;
    PlaceString(bit.identifier, name);
  }
  return cursor;
}

// The texture mappings: the name copied into the allocation at cursor, the scene graph's texture as both the original
// and the current one.
uint8_t* PlaceMappings(scenegraphInst_s* inst, const dbScenegraph_s* sg, uint8_t* cursor) {
  for (int32_t i = 0; i < inst->textureTableSize; ++i) {
    scenegraphInstTextureTable_s& mapping = inst->textureTable[i];
    mapping.name = reinterpret_cast<char*>(cursor);
    const char* name = sg->textureMapping[i];
    cursor += StringLength(name) + 1;
    PlaceString(mapping.name, name);
    mapping.originalTexture = sg->textureList.textureHeaders[i];
    mapping.currentTexture = mapping.originalTexture;
  }
  return cursor;
}

// The instance's tables from its scene graph: their sizes summed, one cleared allocation, and each laid out in turn.
void LayOutTables(scenegraphInst_s* inst, const dbScenegraph_s* sg) {
  uint32_t userBytes = 0;
  inst->nodeCount = sg->visArraySize;
  inst->blendShapeArraySize = sg->blendShapeListSize;
  inst->textureTableSize = sg->textureMappingSize;
  inst->numJoints = sg->numJoints;
  inst->bitParamsSize = sg->bitUnitListSize;
  inst->numExtendedJoints = sg->numExtendedJoints;
  inst->colourDisplacementTableSize = sg->colourDisplacementNameMappingSize;
  scenegraphLayoutUserPointerVertexData(sg->sgRoot, nullptr, &userBytes);

  const uint32_t nodeCount = static_cast<uint32_t>(inst->nodeCount);
  const uint32_t offsetBytes = userBytes != 0 ? nodeCount * kNodeOffsetBytes : 0u;
  uint32_t unitBytes = 0;
  const uint32_t unitCount = static_cast<uint32_t>(inst->blendShapeArraySize);
  if (unitCount != 0) {
    unitBytes = unitCount * kBlendShapeUnitBytes;
    if (static_cast<int32_t>(unitCount) > 0) {
      for (uint32_t i = 0; i != unitCount; ++i) {
        unitBytes += static_cast<uint32_t>(sg->blendShapeList[i].numTargets) * kBlendShapeElementBytes;
      }
    }
  }
  const uint32_t bitBytes = TableWithStrings(static_cast<uint32_t>(inst->bitParamsSize), kBitBytes, true, [sg](uint32_t i) -> const char* { return sg->bitUnitList[i].identifier; });
  const uint32_t mappingBytes = TableWithStrings(static_cast<uint32_t>(inst->textureTableSize), kMappingBytes, false, [sg](uint32_t i) -> const char* { return sg->textureMapping[i]; });
  const uint32_t displacementCount = static_cast<uint32_t>(inst->colourDisplacementTableSize);
  const uint32_t total = displacementCount * kColourDisplacementBytes + nodeCount * kNodeTableBytes + userBytes * 2 + mappingBytes + bitBytes + unitBytes + offsetBytes;
  inst->blockAllocationPtr = total != 0 ? static_cast<uint8_t*>(gl::glMemAllocCleared(total + kTablePaddingBytes)) : nullptr;

  uint8_t* cursor = inst->blockAllocationPtr;
  if (inst->blendShapeArraySize != 0) {
    inst->blendShapeArray = reinterpret_cast<scenegraphInstBlendShapeUnit_s*>(cursor);
    cursor += static_cast<uint32_t>(inst->blendShapeArraySize) * kBlendShapeUnitBytes;
    for (int32_t i = 0; i < inst->blendShapeArraySize; ++i) {
      scenegraphInstBlendShapeUnit_s& unit = inst->blendShapeArray[i];
      unit.sortedTargetListSize = sg->blendShapeList[i].numTargets;
      unit.sortedTargetList = reinterpret_cast<scenegraphInstBlendShapeUnitElement_s*>(cursor);
      cursor += static_cast<uint32_t>(sg->blendShapeList[i].numTargets) * kBlendShapeElementBytes;
    }
  }

  if (inst->nodeCount != 0) {
    const uint32_t nodes = static_cast<uint32_t>(inst->nodeCount);
    cursor = AlignTable(cursor);
    inst->nodeArray = reinterpret_cast<Ptr<ndGroup_s>*>(cursor);
    inst->visArray = reinterpret_cast<int32_t*>(cursor + nodes * sizeof(Ptr<ndGroup_s>));
    inst->lodUnitArray = reinterpret_cast<scenegraphInstLODUnit_s*>(cursor + nodes * (sizeof(Ptr<ndGroup_s>) + sizeof(int32_t)));
    cursor += nodes * (sizeof(Ptr<ndGroup_s>) + sizeof(int32_t) + sizeof(scenegraphInstLODUnit_s));
    if (offsetBytes != 0) {
      inst->dynamicVertexBufferNodeOffsetArray = reinterpret_cast<uint32_t*>(cursor);
      cursor += nodes * kNodeOffsetBytes;
      uint32_t* offsets = inst->dynamicVertexBufferNodeOffsetArray;
      if (offsets != nullptr) {
        std::memset(offsets, 0, static_cast<uint32_t>(sg->visArraySize) * kNodeOffsetBytes);
      }
      uint32_t laidOut = 0;
      scenegraphLayoutUserPointerVertexData(sg->sgRoot, offsets, &laidOut);
    } else {
      inst->dynamicVertexBufferNodeOffsetArray = nullptr;
    }
    if (userBytes != 0) {
      cursor = AlignTable(cursor);
      inst->dynamicVertexBuffer[0] = cursor;
      inst->dynamicVertexBuffer[1] = cursor + userBytes;
      cursor += userBytes * 2;
      scenegraphCopyUserPointerVertexData(sg->sgRoot, inst->dynamicVertexBuffer[0], inst->dynamicVertexBufferNodeOffsetArray);
      scenegraphCopyUserPointerVertexData(sg->sgRoot, inst->dynamicVertexBuffer[1], inst->dynamicVertexBufferNodeOffsetArray);
    }
  }

  if (inst->colourDisplacementTableSize != 0) {
    cursor = AlignTable(cursor);
    inst->colourDisplacementTable = reinterpret_cast<scenegraphInstColourDisplacement_s*>(cursor);
    cursor += static_cast<uint32_t>(inst->colourDisplacementTableSize) * kColourDisplacementBytes;
    PlaceDisplacements(inst, sg);
  }

  if (inst->bitParamsSize != 0) {
    cursor = AlignTable(cursor);
    inst->bitParams = reinterpret_cast<scenegraphInstBitParams_s*>(cursor);
    cursor += static_cast<uint32_t>(inst->bitParamsSize) * kBitBytes;
    cursor = PlaceBits(inst, sg, cursor);
  }

  if (inst->textureTableSize != 0) {
    cursor = AlignTable(cursor);
    inst->textureTable = reinterpret_cast<scenegraphInstTextureTable_s*>(cursor);
    cursor += static_cast<uint32_t>(inst->textureTableSize) * kMappingBytes;
    cursor = PlaceMappings(inst, sg, cursor);
  }

  if (inst->nodeCount != 0) {
    const uint32_t nodes = static_cast<uint32_t>(inst->nodeCount);
    cursor = AlignTable(cursor);
    inst->exportVertexBufferArray[0] = reinterpret_cast<Ptr<gpu::D3DVertexBuffer>*>(cursor);
    inst->exportVertexBufferArray[1] = reinterpret_cast<Ptr<gpu::D3DVertexBuffer>*>(cursor + nodes * sizeof(Ptr<gpu::D3DVertexBuffer>));
  }

  inst->parallaxScaleAndBiasPSConst = static_cast<uint8_t>(ParameterRegister(sg, kSemanticParallaxScaleBias));
  inst->perturbationScalePSConst = static_cast<uint8_t>(ParameterRegister(sg, kSemanticPerturbationScale));
  inst->grayScaleSolidCutoffPSConst = static_cast<uint8_t>(ParameterRegister(sg, kSemanticGrayscaleSolidCutoff));
}

// Each draw mode's technique: the index of the scene graph's technique of its name, -1 when it has none.
void FindTechniques(scenegraphInst_s* inst) {
  const dbScenegraph_s* sg = inst->sg;
  for (uint32_t mode = 0; mode < kDrawModeCount; ++mode) {
    inst->contextLookup[mode] = -1;
    if (sg == nullptr) {
      continue;
    }
    const int32_t count = sg->shaderContextMappingSize;
    if (!(count > 0)) {
      continue;
    }
    const char* name = kDrawModeTechniqueNames[mode];
    const Ptr<char>* techniques = sg->shaderContextMapping;
    for (int32_t j = 0; j < count; ++j) {
      if (gl::glStringCompare(name, techniques[j]) == 0) {
        inst->contextLookup[mode] = j;
        break;
      }
    }
  }
}

// The fur tip buffers' bytes for a vertex buffer node: a float4 per vertex.
constexpr uint32_t kFurTipBytes = 16;

}  // namespace

// meCreateFurPhysicsBuffers(root, inst, desc): each vertex buffer node in the description's passes (the fur's) given its
// two fur tip buffers, a float4 per vertex and cleared, where it has none yet (the fur physics prepass writes them; it
// is not native, so the shells draw along their normals). The walk goes depth first through the nodes that run in the
// passes; as on the console, the root sits below its stack of siblings to visit, so an emptied stack gives the root back,
// and the walk ends at the first group node it comes to.
void meCreateFurPhysicsBuffers(ndGroup_s* root, scenegraphInst_s* inst, const scenegraphFurPhysicsBufferDesc_s* desc) {
  std::vector<ndGroup_s*> pending;
  ndGroup_s* node = root;
  do {
    if ((node->passMask & desc->passMask) != 0) {
      if (node->type == kNodeVertexBuffer) {
        const auto* vertices = reinterpret_cast<const ndVertexBuffer_s*>(node);
        for (const Ptr<Ptr<gpu::D3DVertexBuffer>>& buffers : inst->exportVertexBufferArray) {
          Ptr<gpu::D3DVertexBuffer>& buffer = buffers[node->id];
          if (buffer == nullptr) {
            gpu::D3DVertexBuffer* const made = render::renderCreateVertexBuffer(kFurTipBytes * static_cast<uint32_t>(vertices->numVerticesPerStream), 0, 0);
            render::renderUnlockVertexBuffer(made);
            buffer = made;
          }
        }
      }
      if (node->child != nullptr) {
        if (node->sibling != nullptr) {
          pending.push_back(node->sibling);
        }
        node = node->child;
        continue;
      }
    }
    node = node->sibling;
    if (node == nullptr) {
      node = pending.empty() ? root : pending.back();
      if (!pending.empty()) {
        pending.pop_back();
      }
    }
  } while (node->type != kNodeGroup);
}
DETIP_NATIVE(sub_82277128, meCreateFurPhysicsBuffers);

namespace {

// For a furry scene graph with a fur physics technique and a root that draws fur: the fur tip buffer state reset, the
// scene graph's buffer tables put in this thread's draw workspace (meSetupGlobals, inlined), and the fur tip buffers
// made from a description of the technique.
void PrepareFur(scenegraphInst_s* inst) {
  const dbScenegraph_s* sg = inst->sg;
  if (sg == nullptr || (sg->flags & kScenegraphFlagFur) == 0 || inst->contextLookup[kDrawModeFurPhysics] < 0) {
    return;
  }
  const ndGroup_s* root = sg->sgRoot;
  if (root == nullptr || (root->passMask & kPassMaskFur) == 0) {
    return;
  }
  inst->curVertexBufferExportTargetIdx = 0;
  inst->curVertexBufferExportSourceIdx = 1;
  meSetupGlobals(sg);
  scenegraphFurPhysicsBufferDesc_s desc{};
  desc.passMask = kFurDescPassMask;
  desc.technique = inst->contextLookup[kDrawModeFurPhysics];
  desc.unknown_0C = kFurDescFourthWord;
  desc.unknown_2C = 0.0f;
  meCreateFurPhysicsBuffers(sg->sgRoot, inst, &desc);
}

}  // namespace

// scenegraphInstConstructor(inst, sg): an instance of the scene graph (or an empty one without): every field cleared or
// started, its tables laid out from the scene graph, each draw mode's technique found and, for fur, its fur tip buffers
// made.
void scenegraphInstConstructor(scenegraphInst_s* inst, const dbScenegraph_s* sg) {
  ClearInst(inst, sg);
  if (sg != nullptr) {
    LayOutTables(inst, sg);
  }
  FindTechniques(inst);
  PrepareFur(inst);
}
DETIP_NATIVE(sub_82278FF0, scenegraphInstConstructor);

// meSetupGlobals(sg): the scene graph's vertex buffer, index buffer and vertex declaration tables put in this thread's
// draw workspace.
void meSetupGlobals(const dbScenegraph_s* sg) {
  scenegraphDrawGetWorkspace()->vertexBufferList = sg->vertexBufferList;
  scenegraphDrawGetWorkspace()->indexBufferList = sg->indexBufferList;
  scenegraphDrawGetWorkspace()->vertexDeclarationList = sg->vertexDeclarationList;
}
DETIP_NATIVE(sub_822772E0, meSetupGlobals);

// scenegraphInstDestructor(inst): the device's state reset, each draw node's fur tip buffers released, and the
// instance's allocation freed.
void scenegraphInstDestructor(scenegraphInst_s* inst) {
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  for (int32_t i = 0; i < inst->nodeCount; ++i) {
    for (const Ptr<Ptr<gpu::D3DVertexBuffer>>& buffers : inst->exportVertexBufferArray) {
      if (buffers != nullptr) {
        gpu::D3DVertexBuffer* buffer = buffers[i];
        if (buffer != nullptr) {
          gpu::D3DResource_Release(buffer);
        }
      }
    }
  }
  inst->exportVertexBufferArray[0] = nullptr;
  inst->exportVertexBufferArray[1] = nullptr;
  scenegraphDrawInst_ReleaseMovedMeshes(inst);  // native: the renderer's buffers of the vertices its membranes moved
  if (inst->blockAllocationPtr != nullptr) {
    gl::glMemFree(inst->blockAllocationPtr);
    inst->blockAllocationPtr = nullptr;
  }
}
DETIP_NATIVE(sub_82279A78, scenegraphInstDestructor);

// scenegraphInstSortBlendshapes(inst, tick): once per tick, each blend shape unit's targets sorted by the size of their
// weight, and its largest (at most kMaxBlendShapeInfluences) written to the instance's unit as index and weight.
void scenegraphInstSortBlendshapes(scenegraphInst_s* inst, int32_t tick) {
  const dbScenegraph_s* sg = inst->sg;
  if (sg == nullptr || inst->tickOfLastBlendShapeUpdate == tick) {
    return;
  }
  inst->tickOfLastBlendShapeUpdate = tick;
  if (!(sg->blendShapeListSize > 0)) {
    return;
  }
  // The targets qsort orders, as many as the instance has weights (the original's are in its frame).
  scenegraphInstBlendShapeUnitElement_s targets[kBlendShapeWeightCount];
  uint32_t weightIndex = 0;
  for (int32_t unitIndex = 0; unitIndex < inst->sg->blendShapeListSize; ++unitIndex) {
    const int32_t count = inst->sg->blendShapeList[unitIndex].numTargets;
    for (int32_t i = 0; i < count; ++i, ++weightIndex) {
      targets[i].index = i;
      targets[i].weight = inst->blendShapeWeights[weightIndex];
    }
    crt::qsort(targets, static_cast<uint32_t>(count), sizeof(scenegraphInstBlendShapeUnitElement_s), meBlendShapeQsortComparison);
    const int32_t kept = std::min(count, kMaxBlendShapeInfluences);
    for (int32_t j = 0; j < kept; ++j) {
      scenegraphInstBlendShapeUnit_s& unit = inst->blendShapeArray[unitIndex];
      if (j < unit.sortedTargetListSize) {
        unit.sortedTargetList[j].index = targets[j].index;
      }
      if (j < unit.sortedTargetListSize) {
        unit.sortedTargetList[j].weight = targets[j].weight;
      }
    }
  }
}
DETIP_NATIVE(sub_82279C10, scenegraphInstSortBlendshapes);

namespace {

using serialise::serialiseStream_s;

// The structure type ids of the serialisers.
constexpr uint32_t kTypeIdColourDisplacement = 8007;
constexpr uint32_t kTypeIdBit = 8008;

// The bytes of a scenegraphInstBitParams_s in the guest's memory, which the bit block saves as they are.
constexpr uint32_t kGuestBitSize = 80;

// A table of `count` structures, each a registered structure through `serialise`, with the stream marked as
// serialising a loop.
template <typename T>
void SerialiseTable(serialiseStream_s* stream, T* table, int32_t count, const char* name, uint32_t typeId, int32_t (*serialise)(serialiseStream_s*, T*)) {
  stream->isSerialisingLoop = 1;
  for (int32_t i = 0; i < count; ++i) {
    serialise::RWStructure(stream, &table[i], name, typeId, 1, serialise);
  }
  stream->isSerialisingLoop = 0;
}

// A word of the bit block, big endian as the guest's memory held it.
void PutGuestWord(uint8_t* at, uint32_t value) {
  for (int i = 0; i < 4; ++i) {
    at[i] = static_cast<uint8_t>(value >> (24 - 8 * i));
  }
}

uint32_t GetGuestWord(const uint8_t* at) {
  return static_cast<uint32_t>(at[0]) << 24 | static_cast<uint32_t>(at[1]) << 16 | static_cast<uint32_t>(at[2]) << 8 | at[3];
}

// The words of a scenegraphInstBitParams_s in the guest's order, the identifier (+76) apart: 19 floats and ints.
template <typename Visit>
void VisitBitWords(scenegraphInstBitParams_s* bit, Visit visit) {
  for (mlVec* vec : {&bit->velocity, &bit->positionMS, &bit->centreMS, &bit->pivotMS}) {
    visit(&vec->x);
    visit(&vec->y);
    visit(&vec->z);
  }
  visit(&bit->scale);
  visit(&bit->mappedJoint);
  visit(&bit->originalJoint);
  visit(&bit->pyr.p);
  visit(&bit->pyr.y);
  visit(&bit->pyr.r);
  visit(&bit->isAtRest);
}

// The bits as the guest's block holds them. The identifier is a guest address of the scene graph's asset data, which a
// native bit has none of: it is saved as 0 for none (as every retail save has it) and as its pointer number otherwise.
void BitsToGuest(serialiseStream_s* stream, scenegraphInstBitParams_s* bits, int32_t count, uint8_t* block) {
  for (int32_t i = 0; i < count; ++i) {
    uint8_t* at = block + static_cast<uint32_t>(i) * kGuestBitSize;
    VisitBitWords(&bits[i], [&](auto* field) {
      uint32_t word;
      std::memcpy(&word, field, sizeof(word));
      PutGuestWord(at, word);
      at += 4;
    });
    const char* identifier = bits[i].identifier;
    PutGuestWord(at, identifier == nullptr || stream->streamType != serialise::kStreamWrite ? 0u : serialise::serialiseStreamWriteGetPointerId(stream, identifier));
  }
}

// The bits read back from the guest's block. A saved identifier of 0 is none; any other is a guest address, which
// cannot be resolved, so the bit keeps its own.
void BitsFromGuest(const uint8_t* block, scenegraphInstBitParams_s* bits, int32_t count) {
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t* at = block + static_cast<uint32_t>(i) * kGuestBitSize;
    VisitBitWords(&bits[i], [&](auto* field) {
      const uint32_t word = GetGuestWord(at);
      std::memcpy(field, &word, sizeof(word));
      at += 4;
    });
    if (GetGuestWord(at) == 0) {
      bits[i].identifier = nullptr;
    }
  }
}

}  // namespace

// scenegraphInstColourDisplacement_Serialise(stream, displacement): its name (128 bytes), its base fur gain flag and its
// blend. 1.
int32_t scenegraphInstColourDisplacement_Serialise(serialiseStream_s* stream, scenegraphInstColourDisplacement_s* displacement) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenegraphInstColourDisplacement_s));
  RWString(stream, displacement->name, kColourDisplacementNameSize, "name");
  RWBool(stream, &displacement->doesTargetRequireBaseFurGain, "doesTargetRequireBaseFurGain");
  RWFloat(stream, &displacement->blend, "blend");
  return 1;
}
DETIP_NATIVE(sub_8227A250, scenegraphInstColourDisplacement_Serialise);

// scenegraphInstBitParams_Serialise(stream, bit): its four vectors, its scale, its two joints, its rotation and whether
// it is at rest. 1.
int32_t scenegraphInstBitParams_Serialise(serialiseStream_s* stream, scenegraphInstBitParams_s* bit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenegraphInstBitParams_s));
  RWStructure(stream, &bit->velocity, "velocity", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &bit->positionMS, "positionMS", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &bit->centreMS, "centreMS", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &bit->pivotMS, "pivotMS", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &bit->scale, "scale");
  RWInt(stream, &bit->mappedJoint, "mappedJoint");
  RWInt(stream, &bit->originalJoint, "originalJoint");
  RWStructure(stream, &bit->pyr, "pyr", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWBool(stream, &bit->isAtRest, "isAtRest");
  return 1;
}
DETIP_NATIVE(sub_8227A360, scenegraphInstBitParams_Serialise);

// scenegraphInstTextureTable_Serialise(stream, mapping): the texture it draws with now (a pointer) and the address of
// its own texture field, for the pointers to it. 1.
int32_t scenegraphInstTextureTable_Serialise(serialiseStream_s* stream, scenegraphInstTextureTable_s* mapping) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenegraphInstTextureTable_s));
  RWPointer(stream, &mapping->currentTexture, "currentTexture");
  serialiseStreamRW_AddressX(stream, &mapping->originalTexture, "orig");
  return 1;
}
DETIP_NATIVE(sub_8227A710, scenegraphInstTextureTable_Serialise);

// scenegraphInst_Serialise(stream, inst): the texture blend, the bits (as one block, then one by one when the block did
// not go through), whether it is exploding, its colour displacements, the default, special ability and current variant
// colour indices and the grayscale remapping. 1.
int32_t scenegraphInst_Serialise(serialiseStream_s* stream, scenegraphInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenegraphInst_s));
  RWFloat(stream, &inst->textureBlendVal, "textureBlendVal");
  scenegraphInstBitParams_s* const bits = inst->bitParams;
  if (bits != nullptr) {
    const int32_t count = inst->bitParamsSize;
    // One byte more than the bits take, so an empty block still has an address (a read of a null block reads nothing).
    std::vector<uint8_t> block(static_cast<uint32_t>(count) * kGuestBitSize + 1);
    BitsToGuest(stream, bits, count, block.data());
    RWBlock(stream, block.data(), static_cast<uint32_t>(count) * kGuestBitSize, "bitParams");
    if (stream->streamType == kStreamRead) {
      BitsFromGuest(block.data(), bits, count);
    }
  }
  if (stream->success == 0 && inst->bitParams != nullptr) {
    SerialiseTable(stream, inst->bitParams.get(), inst->bitParamsSize, "bitParams", kTypeIdBit, scenegraphInstBitParams_Serialise);
  }
  RWBool(stream, &inst->isExploding, "isExploding");
  if (inst->colourDisplacementTable != nullptr) {
    SerialiseTable(stream, inst->colourDisplacementTable.get(), inst->colourDisplacementTableSize, "colourDisplacementTable", kTypeIdColourDisplacement, scenegraphInstColourDisplacement_Serialise);
  }
  RWByte(stream, &inst->defaultColourIndex, "defaultColourIndex");
  RWByte(stream, &inst->specialAbilityColourIndex, "specialAbilityColourIndex");
  RWByte(stream, &inst->curVariantColourIndex, "curVariantColourIndex");
  RWFloat(stream, &inst->grayscaleRemappingValue, "grayscaleRemappingValue");
  return 1;
}
DETIP_NATIVE(sub_8227A798, scenegraphInst_Serialise);

}  // namespace detip::native::scenegraph
