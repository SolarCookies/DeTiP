#pragma once

// scenegraph, native (stage 2): the structures of the scene graph code (stage 1 game/scenegraph/) on host data: a
// model's scene graph (dbScenegraph_s) and the draw and cull nodes it is made of, a model instance's state
// (scenegraphInst_s), the traversal state of a draw and the per thread draw workspace.
//
// A model's scene graph and its nodes are native records (docs/native_install.md 10.3): the model loader
// (assets/loaders/model.cpp) builds them from the model's glb (model/<name>.glb, accessorymodel/<name>.glb) and
// its DETIP_scenegraph extension, each field from the extension's field named at it, and the scene graph code reads
// them by name. They are laid out for the host; the console's offsets are in the converter (install/models.cpp)
// and the model check (tests/model_check.cpp). The vertex and index data are the installed form: each vertex
// buffer's elements decoded to floats and its blend shape targets to deltas, each index list as 16 bit indices, kept on
// the CPU for the renderer, which makes the GPU buffers from them.
//
// The instance, traversal and workspace structures are the PDB's (the beta build's, with the retail sizes stage 1 found:
// scenegraphInst_s keeps eleven draw mode contexts in retail, ten in the beta). Every guest address is a Ptr and every
// guest function pointer an Fn (native_ptr.h), so in 32 bit pointer mode their sizes and offsets are the guest's
// (checked below). Parts the PDB has no layout for are unknown_ bytes.

#include <cstdint>

#include "game/ml/ml_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::gpu {

struct D3DSurface;            // a render target or depth surface of the GPU layer
struct D3DVertexBuffer;       // a vertex buffer of the GPU layer
struct D3DVertexDeclaration;  // a vertex declaration of the GPU layer

}  // namespace detip::native::gpu

namespace detip::native::db {

struct dbTexture_s;  // a texture asset (stage 1 game/db)

}  // namespace detip::native::db

namespace detip::native::scenegraph {

using ml::mlMtx44;
using ml::mlRot_s;
using ml::mlVec;
using ml::mlVec4;

// The draw node types (_ndGroup_s.type), as the node function table indexes them.
inline constexpr uint8_t kNodeGroup = 0;
inline constexpr uint8_t kNodeVertexShader = 1;
inline constexpr uint8_t kNodeVertexBuffer = 2;
inline constexpr uint8_t kNodePixelShader = 3;
inline constexpr uint8_t kNodeShaderParams = 4;
inline constexpr uint8_t kNodeRigidIndex = 5;
inline constexpr uint8_t kNodeGeometry = 6;
inline constexpr uint8_t kNodeFurGeometry = 7;
inline constexpr uint32_t kNodeTypeCount = 8;

// _ndGroup_s: what every draw node starts with. The nodes of a model form a tree, each with its index in the
// instance's node tables.
struct ndGroup_s {
  uint8_t type;      // kNode...
  uint8_t passMask;  // the node runs when this and the traversal's pass mask share a bit
  uint16_t id;       // the node's index in scenegraphInst_s.nodeArray and visArray
  Ptr<ndGroup_s> child;
  Ptr<ndGroup_s> sibling;
  Ptr<ndGroup_s> parent;
};

// _ndGroup_s.passMask of a model's root: the model has fur.
inline constexpr uint8_t kPassMaskFur = 0x10;

// The usages of a vertex element (D3DDECLUSAGE), as a technique's fetches and a vertex buffer's elements name them
// ("POSITION", "TEXCOORD"... in the glb). What an element is for (a UV set, bone indices, a colour) is the material
// table's (docs/re/material_table.md), not its usage.
enum : uint8_t {
  kUsagePosition = 0,
  kUsageBlendWeight = 1,
  kUsageBlendIndices = 2,
  kUsageNormal = 3,
  kUsagePSize = 4,
  kUsageTexCoord = 5,
  kUsageTangent = 6,
  kUsageBinormal = 7,
  kUsageTessFactor = 8,
  kUsagePositionT = 9,
  kUsageColor = 10,
  kUsageFog = 11,
  kUsageDepth = 12,
  kUsageSample = 13,
  kUsageCount = 14,
  kUsageUnpaired = 0xFF,  // a fetch no declared element names ("ATTR")
};

// One element a vertex shader's technique fetches (the glb's technique "inputs"): the element (usage and usage_index),
// the stream it is fetched from, where in the console's vertex (offset_dwords, stride_dwords), its Xenos vertex format
// (format, signed, integer, exp_adjust) and the swizzle it is read with (swizzle, other_swizzles; three bits a
// component, 0 to 3 a source component, 4 zero, 5 one).
struct ndVertexFetch_s {
  uint8_t usage;          // kUsage...
  uint8_t usageIndex;
  uint8_t stream;
  uint8_t format;
  uint8_t isSigned;
  uint8_t isInteger;      // 0: normalised
  int8_t expAdjust;
  uint8_t numOtherSwizzles;
  uint16_t swizzle;
  Ptr<uint16_t> otherSwizzles;  // the element fetched again with other swizzles
  uint32_t offsetDwords;
  uint32_t strideDwords;
};

// A technique of a vertex shader node (the glb's "techniques", in the scene graph's technique order): the material
// table's 64 bit hash of the shader (hash, 0 for a technique the node has no shader for) and what it fetches.
struct ndVertexShaderTechnique_s {
  uint64_t hash;
  uint32_t numFetches;
  uint8_t declarationOrder;  // pairing "declaration_order": the fetches were paired with the declaration in its order
  Ptr<ndVertexFetch_s> fetches;
};

// _ndVertexShader_s: a vertex shader node: the shaders the draws under it run, one a technique.
struct ndVertexShader_s {
  ndGroup_s grp;
  uint8_t numTexcoordSets;        // texcoord_sets
  uint8_t numSkinningInfluences;  // skinning_influences
  uint8_t numBlendShapes;         // blend_shapes
  uint16_t flags;                 // flags: kVertexShaderFlag...
  uint16_t declarationIndex;      // the vertex declaration the node's init gives it
  uint32_t numTechniques;
  Ptr<ndVertexShaderTechnique_s> techniques;
};

// ndVertexShader_s.flags: the draws are tessellated; the blend shape targets are packed (2_10_10_10).
inline constexpr uint16_t kVertexShaderFlagPackedBlendShapes = 0x80;
inline constexpr uint16_t kVertexShaderFlagTessellated = 0x800;

// A vertex buffer's stream as the console held it (the glb's "streams"): its size in bytes, the vertex stride and the
// buffer index the node's init gives it. Stream 0 holds the vertices, streams 1 on the blend shape targets. The bytes
// are not installed: the vertices are the node's elements, the targets its targets.
struct ndVertexBufferStream_s {
  uint32_t size;
  uint16_t stride;
  uint16_t bufferIndex;
};

// An element of a vertex buffer's vertices (the glb's "elements"): every stream 0 element a technique of the vertex
// shader before it fetches, decoded once at install to its raw components as floats, before any swizzle. On the CPU
// the node's vertices interleave them: the element's components start at offsetFloats of each vertex.
struct ndVertexElement_s {
  uint8_t usage;          // kUsage...
  uint8_t usageIndex;
  uint8_t format;         // the Xenos vertex format it was decoded from
  uint8_t isSigned;
  uint8_t isInteger;
  uint8_t numComponents;  // components, 1 to 4
  uint16_t offsetFloats;  // in the node's CPU vertex
  uint32_t offsetDwords;  // offset_dwords: where it sat in the console's vertex
};

// A blend shape target of a vertex buffer (the glb's "targets"): its name and each vertex's position delta, decoded as
// the renderer decodes the console's (raw * (scale / 1022) + scale * -0.5).
struct ndVertexBufferTarget_s {
  Ptr<char> name;
  uint32_t stream;  // its console stream, 1 on
  Ptr<mlVec> deltas;
};

// _ndVertexBuffer_s: a vertex buffer node. isDynamic marks one drawn from CPU vertex data (user pointer data), which
// every instance keeps a copy of.
struct ndVertexBuffer_s {
  ndGroup_s grp;
  uint8_t isDynamic;                // dynamic
  uint8_t numStreamLists;           // the streams' count
  uint8_t blendShapeIndex;          // blend_unit: the scene graph's blend shape unit, kNoBlendShapeUnit for none
  uint8_t numBlendShapeInfluences;  // blend_influences
  float blendShapeScale;            // blend_scale
  int32_t numVerticesPerStream;     // vertex_count
  Ptr<ndVertexBufferStream_s> streamLists;  // streams
  // The CPU vertices: numVerticesPerStream vertices of vertexStride bytes, the elements interleaved as floats.
  uint32_t numElements;
  Ptr<ndVertexElement_s> elements;
  uint32_t vertexStride;
  Ptr<float> vertices;
  uint32_t numTargets;
  Ptr<ndVertexBufferTarget_s> targets;
};

inline constexpr uint8_t kNoBlendShapeUnit = 255;

// _ndPixelShader_s: a pixel shader per technique (the traversal's shader context picks one): the material table's hash
// of each (the glb's "techniques", 0 for a technique the node has no shader for).
struct ndPixelShader_s {
  ndGroup_s grp;
  uint16_t flags;  // flags: bit 0, the node draws in the shadow pass
  uint16_t numTechniques;
  Ptr<uint64_t> techniques;
};

// A texture layer of a shader params node: the instance's texture table entry it binds to the next sampler, and how
// (flags bit 0 wraps U, else clamps; bit 1 the same for V).
struct ndShaderParamsLayer_s {
  uint16_t texture;
  uint16_t flags;
};

// A colour displacement of a shader params node: the offset, gain and velvet gain rows its blend scales.
struct ndShaderParamsColourDisplacement_s {
  mlVec offset;
  mlVec gain;
  mlVec velvetGain;
};

// A UV animation of a shader params node (docs/re/models.md 5.4): the scroll rates, the rotation rate, two more
// rates and the vertex shader register the texture matrix goes to.
struct ndShaderParamsUvAnimation_s {
  float scrollU;
  float scrollV;
  float rotation;
  float a;
  float b;
  uint32_t reg;
};

// _ndShaderParams_s: a node setting a material's pixel shader constants and textures.
struct ndShaderParams_s {
  ndGroup_s grp;
  uint8_t grayScaleSolidCutoff;   // grayscale_cutoff
  uint8_t numLayers;              // the layers' count
  uint16_t flags;                 // flags: kShaderParams...
  uint8_t psConstReg_Offset;      // colour_displacement_registers[0]
  uint8_t psConstReg_Gain;        // [1]
  uint8_t psConstReg_VelvetGain;  // [2]
  uint8_t colourDisplacementSize; // the colour displacements' count
  float parallaxScale;            // parallax[0]
  float parallaxBias;             // parallax[1]
  uint8_t alphaToCoverageMode;    // alpha_to_coverage
  uint8_t numUniqueUVSets;        // the UV animations' count
  uint16_t perturbationScale;     // perturbation_scale_half: a half float
  Ptr<ndShaderParamsLayer_s> layer;                             // layers
  Ptr<ndShaderParamsColourDisplacement_s> colourDisplacement;   // colour_displacement
  Ptr<ndShaderParamsUvAnimation_s> uniqueUVSetList;             // uv_animation
};

// ndShaderParams_s.flags a shadow pass runs the node for.
inline constexpr uint16_t kShaderParamsShadowFlags = 0x9;

// _ndRigidIndex_s: a bone palette: the joints whose matrices the draws under it skin with (the glb's "joints").
struct ndRigidIndex_s {
  ndGroup_s grp;
  uint16_t numJoints;
  Ptr<uint16_t> joints;
};

// The most switch conditions a geometry node has, and the most level of detail index lists.
inline constexpr uint32_t kGeometryMaxSwitches = 4;
inline constexpr uint32_t kGeometryLodLevels = 8;
inline constexpr uint32_t kGeometryLodDistances = 7;

// ndGeometry_s.primitiveType: a triangle strip; anything else a list. Level of detail lists are always lists.
inline constexpr uint8_t kPrimitiveStrip = 1;

// A level of detail index list of a geometry node (the glb's "lods"): its 16 bit indices (a list), how many, the
// triangles the shadow pass leaves off its end, and the index buffer the node's init gives it (kNoIndexBuffer for a
// level the node has no list for).
struct ndGeometryLod_s {
  Ptr<uint16_t> indices;
  uint16_t numIndices;
  uint16_t shadowTrim;
  uint16_t indexBufferIndex;
};

inline constexpr uint16_t kNoIndexBuffer = 0xFFFF;

// _ndGeometry_s (and the start of _ndFurGeometry_s): a draw: its index list (indices, a list or a strip) or its levels
// of detail, the switch conditions that must hold for it to draw (two bits of the instance's switch bytes per switch),
// the centre its level of detail is picked from, the distances that pick it and the tessellation of a tessellated draw.
struct ndGeometry_s {
  ndGroup_s grp;
  uint8_t numSwitchConditions;      // the switches' count
  uint8_t primitiveType;            // primitive: kPrimitiveStrip for "strip"
  uint16_t indexBufferIndex;        // the index buffer the node's init gives its own list
  uint32_t numIndices;              // index_count: the node's own list, 0 with levels of detail
  uint32_t numPrimitives;           // primitives
  uint32_t flags;                   // flags: bit 0 double sided, bit 1 a user pointer draw, bit 8 (native, a mod's model) farthest first
  uint32_t numUserVertices;         // user_vertex_count: the vertices a user pointer draw reads
  Ptr<uint16_t> indices;            // the node's own list, null with levels of detail
  int16_t switchIds[kGeometryMaxSwitches];     // switches[i].id
  int16_t switchValues[kGeometryMaxSwitches];  // switches[i].value
  mlVec centre;                     // centre
  ndGeometryLod_s lods[kGeometryLodLevels];  // lods by level; numIndices 0 for a level with no list
  float lodDistances[kGeometryLodDistances];  // lod_distances
  float tessellationParams[2];      // tessellation
  float tessellationRamp[4];        // tessellation_ramp
  uint32_t shadowTrim;              // shadow_trim
  uint32_t vertexBufferNodeId;      // the vertex buffer node above it (its init copies the node's index and stride)
  uint16_t vertexStride;
  uint16_t mesh;                    // the glb's mesh of the draw, kNoMesh for none (the renderer's MeshRef)
};

inline constexpr uint16_t kNoMesh = 0xFFFF;

// _ndFurGeometry_s: a fur draw: the geometry and its shells (the glb's "fur").
struct ndFurGeometry_s {
  ndGeometry_s geometry;
  uint16_t baseTexture;         // base_texture
  uint8_t shellNormalTexture;   // shell_normal_texture
  uint8_t shellTexture;         // shell_texture
  float hairLength;             // hair_length
  uint32_t furFlags;            // flags
};

// _ndVisGroup_s: a node of a model's cull tree: the draw nodes (by index) it picks the LOD of and enables.
struct ndVisGroup_s {
  uint8_t type;  // kVis...
  uint8_t pad_01;
  uint16_t targetNodeIdListSize;
  Ptr<uint16_t> targetNodeIdList;
  Ptr<ndVisGroup_s> child;
  Ptr<ndVisGroup_s> sibling;
  Ptr<ndVisGroup_s> parent;
};

// ndVisGroup_s.type: the root (where a walk ends), always visible, and bounded by a box (ndVisGroupAABB_s).
inline constexpr uint8_t kVisRoot = 0;
inline constexpr uint8_t kVisAlways = 1;
inline constexpr uint8_t kVisAABB = 2;

// A bounded cull tree node: the box its draw nodes lie in.
struct ndVisGroupAABB_s {
  ndVisGroup_s grp;
  mlVec boundsMin;
  mlVec boundsMax;
};

// dbModelTextureUnit_s: a model's textures.
struct dbModelTextureUnit_s {
  uint32_t numTextures;
  Ptr<Ptr<db::dbTexture_s>> textureHeaders;
  Ptr<Ptr<uint8_t>> textureAssetId;  // per texture the shared texture's asset name, null for one of the model's own
};

// A blend shape unit of a scene graph (the glb's "blend_shape_units"): the names of the blend shape targets of the
// vertex buffers that name it, and a word a target that is 0 in every model (not installed: the loader gives them
// cleared; nothing native reads them).
struct dbBlendShapeUnit_s {
  Ptr<Ptr<char>> targetNames;
  Ptr<uint32_t> targetWords;
  int32_t numTargets;
};

// The bytes of a custom shader constant's name, its terminator included.
inline constexpr uint32_t kShaderConstNameSize = 32;

// A custom shader constant of a scene graph (the glb's "vertex_constants" and "pixel_constants"): its name, the
// registers it takes, its register and the semantic its name stands for (found by scenegraphDrawInitModel).
struct dbCustomShaderConst_s {
  char name[kShaderConstNameSize];
  uint32_t count;
  int32_t reg;
  int32_t semantic;
};

// A bit unit of a scene graph (the glb's "bits"): a movable part (a break piece), the joints it maps to, its rest
// placement and box, its name and three words no reader reads (tail).
struct dbBitUnit_s {
  int32_t originalJoint;  // original_joint
  int32_t mappedJoint;    // mapped_joint
  mlVec position;         // position
  mlVec pivot;            // pivot
  mlVec boxMin;           // box_min
  mlVec boxMax;           // box_max
  Ptr<char> identifier;   // identifier, null for none
  uint32_t unknown_3C[3]; // tail
};

// A vertex or index buffer header of a scene graph's buffer tables (32 bytes), the GPU layer's.
struct scenegraphBuffer_s {
  uint8_t header[32];
};

// A vertex buffer vertex a membrane joint stands for: its draw node and the vertex's index in it (8 bytes).
struct dbScenegraphMembraneVertex_s {
  uint32_t node;
  uint32_t offset;
};

// A pose joint a fixed membrane joint is carried by, and its weight (8 bytes).
struct dbScenegraphMembraneWeight_s {
  uint16_t joint;
  uint8_t unknown_02[2];
  float weight;
};

// A membrane joint of a model's scene graph (48 bytes on the guest; names proposed): the vertex buffer vertices it
// moves, its rest position, the triangles it is a corner of, whether it is fixed, the pose joints that carry it, and
// the stiffness and distance it is held by.
struct dbScenegraphMembraneJoint_s {
  Ptr<const dbScenegraphMembraneVertex_s> vertices;
  int32_t vertexCount;
  ml::mlVec position;
  Ptr<const uint16_t> triangles;
  int32_t triangleCount;
  uint32_t fixed;
  Ptr<const dbScenegraphMembraneWeight_s> weights;
  int32_t weightCount;
  float stiffness;
  float maxDistance;
};

// A membrane of a model's scene graph (dbScenegraph_s.membraneUnitList, 32 bytes on the guest; names proposed): its
// type, stiffness, joints, constraints (two u16 joint indices each) and triangles (three u16 joint indices each). The
// install fills these from the model's glb.
struct dbScenegraphMembraneUnit_s {
  int32_t type;
  float stiffness;
  Ptr<const dbScenegraphMembraneJoint_s> joints;
  uint32_t jointCount;
  Ptr<const uint16_t> constraints;
  uint32_t constraintCount;
  Ptr<const uint16_t> triangles;
  uint32_t triangleCount;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(dbScenegraphMembraneJoint_s) == 48 && sizeof(dbScenegraphMembraneUnit_s) == 32 && sizeof(dbScenegraphMembraneWeight_s) == 8);
#endif

// dbScenegraph_s: a model's scene graph (its unit 0), from the glb's DETIP_scenegraph extension: the draw node tree
// (nodes), the cull tree (cull_tree), the texture unit (textures; texture_slot_names its mapping names), the blend
// shape units, the constant tables and bases, the technique names (techniques), the colour displacement names, the bit
// units (bits), the joint counts, the buffer table sizes the node inits fill, the flags and the fur physics constraint.
// The buffer tables and the game side allocation are made by scenegraphDrawInitModel; the membrane units come from the
// extension's membrane_units (a model converted before converter 10 has none).
struct dbScenegraph_s {
  Ptr<ndGroup_s> sgRoot;
  Ptr<ndVisGroup_s> visRoot;
  dbModelTextureUnit_s textureList;
  Ptr<Ptr<char>> textureMapping;  // the texture mapping names
  int32_t textureMappingSize;
  int32_t numJoints;
  Ptr<dbBlendShapeUnit_s> blendShapeList;
  int32_t blendShapeListSize;
  Ptr<dbCustomShaderConst_s> customVsConstList;
  int32_t customVsConstListSize;
  int32_t vsConstBase;
  Ptr<dbCustomShaderConst_s> customPsConstList;
  int32_t customPsConstListSize;
  int32_t psConstBase;
  Ptr<Ptr<char>> shaderContextMapping;  // the technique names
  int32_t shaderContextMappingSize;
  int32_t visArraySize;  // the draw node count
  Ptr<Ptr<char>> colourDisplacementNameMapping;
  int32_t colourDisplacementNameMappingSize;
  Ptr<dbBitUnit_s> bitUnitList;
  int32_t bitUnitListSize;
  int32_t numExtendedJoints;
  Ptr<scenegraphBuffer_s> vertexBufferList;
  int32_t vertexBufferListSize;
  Ptr<scenegraphBuffer_s> indexBufferList;
  int32_t indexBufferListSize;
  Ptr<Ptr<gpu::D3DVertexDeclaration>> vertexDeclarationList;
  int32_t vertexDeclarationListSize;
  int32_t shadersHaveBeenBuilt;
  Ptr<const dbScenegraphMembraneUnit_s> membraneUnitList;
  int32_t membraneUnitListSize;
  Ptr<uint8_t> gamesideAllocationPtr;  // the vertex buffer, index buffer and declaration tables, in one block
  int32_t maxNumBlendShapeInfluences;
  uint32_t flags;  // kScenegraphFlag...
  float furPhysicsSphereConstraintOffset;
  float furPhysicsSphereConstraintRadius;
  Ptr<void> spare_1;
};

// dbScenegraph_s.flags: the model has fur; its fur physics prepass uses its own sphere (furPhysicsSphereConstraint
// Offset and Radius, in hair lengths) rather than the game's 2.5 and 2.3.
inline constexpr uint32_t kScenegraphFlagFur = 0x1;
inline constexpr uint32_t kScenegraphFlagFurSphere = 0x4;

// dbScenegraphInitStruct_s: what the node inits count while a model is set up.
struct dbScenegraphInitStruct_s {
  int32_t vertexBufferListSize;
  int32_t indexBufferListSize;
  int32_t vertexShaderListSize;
  int32_t pixelShaderListSize;
  int32_t vertexDeclarationListSize;
};

struct scenegraphInst_s;
struct scenegraphDrawTraversalState_s;

// scenegraphDrawNodeFuncTable: the functions of a draw node type (the renderer's).
struct scenegraphDrawNodeFuncTable {
  Fn<void (*)(ndGroup_s* node, int32_t delta, void* table)> relocate;
  Fn<void (*)(ndGroup_s* node, const dbScenegraph_s* sg, dbScenegraphInitStruct_s* context)> init;
  Fn<void (*)(ndGroup_s* node)> release;
  Fn<void (*)(ndGroup_s* node, scenegraphInst_s* inst, scenegraphDrawTraversalState_s* state)> render;
};

// scenegraphInstBlendShapeUnitElement_s: a blend shape target and its weight.
struct scenegraphInstBlendShapeUnitElement_s {
  int32_t index;
  float weight;
};

// The most blend shape targets of a unit that are applied: its largest weights after the sort.
inline constexpr int32_t kMaxBlendShapeInfluences = 8;

// scenegraphInstBlendShapeUnit_s: a blend shape unit's targets sorted by weight.
struct scenegraphInstBlendShapeUnit_s {
  Ptr<scenegraphInstBlendShapeUnitElement_s> sortedTargetList;
  int32_t sortedTargetListSize;
};

// scenegraphInstTextureTable_s: a texture mapping of an instance, by name; the texture it draws with now and the
// model's own.
struct scenegraphInstTextureTable_s {
  Ptr<char> name;
  Ptr<db::dbTexture_s> currentTexture;
  Ptr<db::dbTexture_s> originalTexture;
};

// scenegraphInstBitParams_s: a movable part of an instance and the joint matrix it builds.
struct scenegraphInstBitParams_s {
  mlVec velocity;
  mlVec positionMS;
  mlVec centreMS;
  mlVec pivotMS;
  float scale;
  int32_t mappedJoint;  // the matrix it builds, by index
  int32_t originalJoint;
  mlRot_s pyr;
  int32_t isAtRest;
  Ptr<char> identifier;
};

// The bytes of scenegraphInstColourDisplacement_s.name, its terminator included.
inline constexpr uint32_t kColourDisplacementNameSize = 128;

// scenegraphInstColourDisplacement_s: a colour displacement of an instance and how much of it is blended in.
struct scenegraphInstColourDisplacement_s {
  char name[kColourDisplacementNameSize];
  int32_t doesTargetRequireBaseFurGain;
  float blend;
};

// scenegraphInstLODUnit_s: the LOD a draw node picked and its tessellation.
struct scenegraphInstLODUnit_s {
  int32_t lodLevel;
  float tessellationLevel;
};

// The blend shape target weights an instance holds, for all its units.
inline constexpr uint32_t kBlendShapeWeightCount = 52;

// The draw modes, each with its technique (shader context) name.
inline constexpr uint32_t kDrawModeCount = 11;
inline constexpr uint32_t kDrawModeLastPass = 7;
inline constexpr uint32_t kDrawModeShadow = 9;
inline constexpr uint32_t kDrawModeFurPhysics = 10;

// scenegraphInst_s: a model instance's own state, its tables in one allocation (blockAllocationPtr) laid out by the
// constructor.
struct scenegraphInst_s {
  Ptr<const dbScenegraph_s> sg;
  int32_t nodeCount;
  Ptr<int32_t> visArray;            // a word per draw node, nonzero when enabled
  Ptr<Ptr<ndGroup_s>> nodeArray;    // the draw nodes by index
  float blendShapeWeights[kBlendShapeWeightCount];  // every blend shape unit's target weights in turn
  Ptr<scenegraphInstBlendShapeUnit_s> blendShapeArray;
  int32_t blendShapeArraySize;
  int32_t tickOfLastBlendShapeUpdate;
  Ptr<mlMtx44> posePtr;
  int32_t numExtendedJoints;
  int32_t numJoints;
  int32_t vsConstBase;
  uint8_t enableReflectedColour;
  uint8_t solidColourEnabled;
  uint8_t useOpaqueDithering;
  uint8_t pad_FF;
  uint32_t solidColour;      // RGBA, red in the high byte
  uint32_t ambientOverride;  // RGBA
  int32_t isAmbientOverrideEnabled;
  int32_t disableDesaturation;
  float textureBlendVal;
  Ptr<scenegraphInstTextureTable_s> textureTable;
  int32_t textureTableSize;
  Ptr<scenegraphInstBitParams_s> bitParams;
  int32_t bitParamsSize;
  int32_t isExploding;
  Ptr<scenegraphInstColourDisplacement_s> colourDisplacementTable;
  int32_t colourDisplacementTableSize;
  Ptr<uint8_t> dynamicVertexBuffer[2];             // two copies of the model's user pointer vertex data
  Ptr<uint32_t> dynamicVertexBufferNodeOffsetArray;  // each vertex buffer node's offset into them
  uint8_t parallaxScaleAndBiasPSConst;
  uint8_t perturbationScalePSConst;
  uint8_t grayScaleSolidCutoffPSConst;
  uint8_t defaultColourIndex;
  uint8_t specialAbilityColourIndex;
  uint8_t curVariantColourIndex;
  uint8_t pad_142[2];
  float grayscaleRemappingValue;
  Ptr<Ptr<gpu::D3DVertexBuffer>> exportVertexBufferArray[2];  // the fur tip buffers, one per draw node
  int32_t curVertexBufferExportTargetIdx;
  int32_t curVertexBufferExportSourceIdx;
  int32_t tickOfLastExportUpdate;
  Ptr<scenegraphInstLODUnit_s> lodUnitArray;
  int32_t useLodDistanceOverride;
  float lodDistanceOverride;
  Ptr<uint8_t> blockAllocationPtr;
  int32_t contextLookup[kDrawModeCount];  // each draw mode's technique, -1 for none
};

// scenegraphDrawTraversalState_s: the state a draw carries down a model's draw nodes.
struct scenegraphDrawTraversalState_s {
  uint32_t passMask;
  uint32_t frameCounter;
  int32_t shaderContextIndex;
  int32_t furLayerJump;
  Ptr<gpu::D3DVertexBuffer> curVertexShaderTargetPtr;
  Ptr<gpu::D3DVertexBuffer> curVertexShaderSourcePtr;
  int32_t maxExportIndex;
  int32_t exportStreamIndex;
  int32_t skipChildrenFlag;
  int32_t enableTessellation;
  int32_t curDoubleBufferRenderableIdx;
  float elapsedSecs;
};

// _D3DVIEWPORT9: a viewport in pixels and its depth range.
struct scenegraphViewport_s {
  uint32_t x;
  uint32_t y;
  uint32_t width;
  uint32_t height;
  float minZ;
  float maxZ;
};

// The depth of each matrix stack of the draw workspace.
inline constexpr uint32_t kMtxStackDepth = 16;

// scenegraphDrawStaticWorkspace_s: one bounded thread's draw state (the retail layout).
struct scenegraphDrawStaticWorkspace_s {
  mlVec4 grassParams;
  float shadowReceivingStrength;
  float shadowKernelScale;
  int32_t isFurEnabled;
  uint32_t isFurEnabledCount;  // the fur shells
  int32_t drawMode;
  int32_t enableViewProjectionSetting;
  float grayScaleRemappingValue;
  float globalTessellationValue;
  float globalTessellationScale;
  float globalTessellationOffset;
  int32_t wireframeMode;
  int32_t fadeShadowBufferContribution;
  mlMtx44 basis;
  mlMtx44 invBasis;
  mlMtx44 view;
  mlMtx44 projection;
  mlMtx44 projDrawModeMtx;
  mlVec cameraPosition;
  mlMtx44 viewMtxStack[kMtxStackDepth];
  mlMtx44 projMtxStack[kMtxStackDepth];
  uint32_t viewMtxStackSize;
  uint32_t projMtxStackSize;
  int32_t cullMode;
  Ptr<scenegraphBuffer_s> vertexBufferList;  // the scene graph being drawn's
  Ptr<scenegraphBuffer_s> indexBufferList;
  Ptr<Ptr<gpu::D3DVertexDeclaration>> vertexDeclarationList;
  int32_t opaqueAlphaBlend;
  int32_t curShadowBuffer;
  int32_t furLayerJump;
  mlVec furTranslationDelta;
  int32_t currentContextIndex;
  Ptr<gpu::D3DSurface> curRenderTarget;
  Ptr<gpu::D3DSurface> curDepthStencilSurface;
  scenegraphViewport_s curViewport;
  int32_t isUsingFloatingPointDepthBuffer;
  int32_t isStateValid;
  mlVec4 uvScaleOffset;
};

// The bounded threads, each with its own draw workspace.
inline constexpr uint32_t kDrawWorkspaceCount = 6;

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes.
static_assert(sizeof(ndGroup_s) == 0x10 && sizeof(ndVisGroup_s) == 0x14 && sizeof(ndVisGroupAABB_s) == 0x2C && sizeof(dbModelTextureUnit_s) == 0xC && sizeof(dbScenegraph_s) == 0x9C);
static_assert(sizeof(scenegraphDrawNodeFuncTable) == 0x10 && sizeof(scenegraphInstBlendShapeUnit_s) == 0x8 && sizeof(scenegraphInstTextureTable_s) == 0xC && sizeof(scenegraphInstBitParams_s) == 0x50);
static_assert(sizeof(scenegraphInst_s) == 0x198 && sizeof(scenegraphDrawTraversalState_s) == 0x30 && sizeof(scenegraphDrawStaticWorkspace_s) == 0x9F8);
#endif
static_assert(sizeof(dbCustomShaderConst_s) == 0x2C && sizeof(dbScenegraphInitStruct_s) == 0x14 && sizeof(scenegraphBuffer_s) == 0x20);
static_assert(sizeof(scenegraphInstBlendShapeUnitElement_s) == 0x8 && sizeof(scenegraphInstColourDisplacement_s) == 0x88 && sizeof(scenegraphInstLODUnit_s) == 0x8 && sizeof(scenegraphViewport_s) == 0x18);

}  // namespace detip::native::scenegraph
