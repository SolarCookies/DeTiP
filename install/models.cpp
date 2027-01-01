#include "install/models.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <format>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#include "install/asset_reader.h"
#include "install/gltf.h"
#include "install/gltf_materials.h"
#include "install/material_table.h"
#include "install/xenos/shader.h"
#include "install/xenos/vertex_decode.h"

namespace detip::install {

namespace {

using xenos::VertexFetch;

constexpr const char* kExtension = "DETIP_scenegraph";
// 2: the model's other units by name (units), the scene graph's buffer table sizes, each bit unit's box and tail.
// 3: the vertex path (unit 21) by name; a model's extras (modelextras), which have no scene graph.
constexpr uint32_t kExtensionVersion = 3;
constexpr size_t kWarningsKept = 8;
constexpr int kMaxDepth = 512;

// dbModel_s: its unit table ({u32 id, pointer} each) and the id of the scene graph's unit.
constexpr uint32_t kModelUnits = 0, kModelUnitCount = 4, kModelFlags = 8, kUnitBytes = 8, kUnitScenegraph = 0;

// dbScenegraph_s (native game/scenegraph/scenegraph_types.h), as the asset holds it.
namespace sg {
constexpr uint32_t kRoot = 0, kVisRoot = 4, kNumTextures = 8, kTextureHeaders = 12, kTextureAssetIds = 16, kTextureMapping = 20, kTextureMappingSize = 24;
constexpr uint32_t kNumJoints = 28, kBlendShapeList = 32, kBlendShapeListSize = 36, kVsConstList = 40, kVsConstListSize = 44, kVsConstBase = 48;
constexpr uint32_t kPsConstList = 52, kPsConstListSize = 56, kPsConstBase = 60, kTechniques = 64, kTechniqueCount = 68, kVisArraySize = 72;
constexpr uint32_t kColourDisplacementNames = 76, kColourDisplacementCount = 80, kBitUnits = 84, kBitUnitCount = 88, kNumExtendedJoints = 92;
constexpr uint32_t kVertexBufferListSize = 100, kIndexBufferListSize = 108, kVertexDeclarationListSize = 116;
constexpr uint32_t kMembranes = 124, kMembraneCount = 128, kMaxBlendShapeInfluences = 136, kFlags = 140, kFurConstraintOffset = 144, kFurConstraintRadius = 148;
constexpr uint32_t kBlendUnitBytes = 12, kBlendUnitNames = 0, kBlendUnitCount = 8;
constexpr uint32_t kConstBytes = 44, kConstNameBytes = 32, kConstCount = 32, kConstRegister = 36;
constexpr uint32_t kBitUnitBytes = 72, kBitOriginalJoint = 0, kBitMappedJoint = 4, kBitPosition = 8, kBitPivot = 20, kBitBoxMin = 0x20, kBitBoxMax = 0x2C, kBitIdentifier = 0x38, kBitTail = 0x3C, kBitTailWords = 3;
}  // namespace sg

// A membrane unit of the scene graph (32 bytes; dbScenegraphGetMembraneBoundingBox 821FBEF0 and meGetStreamDataSize
// 821FC000 read it): its type and stiffness, its joints, its constraints (two u16 joints each) and its triangles (three
// u16 joints each). A joint (48 bytes): the vertex buffer vertices it moves ({u32 node, u32 vertex} each), its rest
// position, the triangles it is a corner of (u16 each), whether it is fixed, the pose joints that carry it ({u16 joint,
// pad, f32 weight} each), and the stiffness and distance it is held by.
namespace mb {
constexpr uint32_t kUnitBytes = 32, kType = 0, kStiffness = 4, kJoints = 8, kJointCount = 12, kConstraints = 16, kConstraintCount = 20, kTriangles = 24, kTriangleCount = 28;
constexpr uint32_t kJointBytes = 48, kVertices = 0, kVertexCount = 4, kPosition = 8, kJointTriangles = 20, kJointTriangleCount = 24, kFixed = 28, kWeights = 32, kWeightCount = 36, kJointStiffness = 40, kMaxDistance = 44;
constexpr uint32_t kVertexBytes = 8, kWeightBytes = 8, kWeightValue = 4;
// Sanity limits for a damaged asset.
constexpr uint32_t kMaxUnits = 64, kMaxJoints = 65536, kMaxList = 1u << 20;
}  // namespace mb

// The draw nodes (docs/re/scenegraph.md, docs/re/models.md 8).
enum NodeType : uint8_t { kGroup = 0, kVertexShader = 1, kVertexBuffer = 2, kPixelShader = 3, kShaderParams = 4, kRigidIndex = 5, kGeometry = 6, kFurGeometry = 7 };
constexpr const char* kNodeNames[] = {"group", "vertex_shader", "vertex_buffer", "pixel_shader", "shader_params", "rigid_index", "geometry", "fur_geometry"};
constexpr uint32_t kNodeType = 0, kNodePassMask = 1, kNodeId = 2, kNodeChild = 4, kNodeSibling = 8;

// Where a shader container sits after the object a technique slot points at (scan_materials OBJECT_BEFORE_HEADER).
constexpr uint32_t kVertexObjectBytes = 0x368, kPixelObjectBytes = 0x28;

namespace vs {
constexpr uint32_t kTexcoordSets = 17, kSkinning = 18, kBlendShapes = 19, kFlags = 20, kTechniqueCount = 24, kTechniques = 28, kTechniqueBytes = 8;
constexpr uint16_t kFlagPackedBlendShape = 0x80;
}  // namespace vs
namespace vb {
constexpr uint32_t kDynamic = 16, kStreamCount = 17, kBlendUnit = 18, kBlendInfluences = 19, kBlendScale = 20, kVertexCount = 24, kStreams = 28;
constexpr uint32_t kStreamBytes = 12, kStreamData = 0, kStreamSize = 4, kStreamStride = 8;
constexpr uint8_t kNoBlendUnit = 255;
}  // namespace vb
namespace ps {
constexpr uint32_t kFlags = 16, kTechniqueCount = 18, kTechniques = 20, kTechniqueBytes = 8;
}  // namespace ps
namespace sp {
constexpr uint32_t kGrayscaleCutoff = 16, kLayerCount = 17, kFlags = 18, kOffsetRegister = 20, kGainRegister = 21, kVelvetGainRegister = 22, kColourDisplacementCount = 23;
constexpr uint32_t kParallaxScale = 24, kParallaxBias = 28, kAlphaToCoverage = 32, kUvAnimationCount = 33, kPerturbationScale = 34, kLayers = 36, kColourDisplacement = 40, kUvAnimation = 44;
constexpr uint32_t kLayerBytes = 4, kColourDisplacementBytes = 36, kUvAnimationBytes = 24;
}  // namespace sp
namespace ri {
constexpr uint32_t kCount = 16, kJoints = 20;
}  // namespace ri
namespace geo {
constexpr uint32_t kSwitchCount = 16, kPrimitive = 17, kIndexCount = 20, kPrimitives = 24, kFlags = 28, kUserVertexCount = 32, kIndices = 40;
constexpr uint32_t kSwitchIds = 0x2C, kSwitchValues = 0x34, kMaxSwitches = 4, kCentre = 60;
constexpr uint32_t kLodIndices = 72, kLodTrims = 104, kLodCounts = 106, kLodSlots = 8, kLodDistances = 156, kLodDistanceCount = 7;
constexpr uint32_t kTessellation = 184, kTessellationRamp = 192, kShadowTrim = 216;
constexpr uint32_t kFurBaseTexture = 228, kFurShellNormal = 230, kFurShell = 231, kFurHairLength = 232, kFurFlags = 236;
constexpr uint8_t kStrip = 1;
}  // namespace geo
namespace vis {
constexpr uint32_t kType = 0, kTargetCount = 2, kTargets = 4, kChild = 8, kSibling = 12, kBoundsMin = 20, kBoundsMax = 32;
constexpr uint8_t kAabb = 2;
}  // namespace vis

// The model's other units (docs/native_install.md 2.3, Units), by id, as the game's readers read them.
namespace unit {
constexpr uint32_t kLocators = 2, kVolumes = 4, kExtent = 5, kJointMap = 8, kAStar = 9, kGardenSetup = 10, kLights = 17, kVertexPath = 21, kSwitches = 24;
// Locators: a count, then 52 byte records: u16 id, i16 joint, a 3 by 4 matrix whose last column is the position.
constexpr uint32_t kLocatorBytes = 52, kLocatorJoint = 2, kLocatorMatrix = 4;
// The A* break connections (unit 14, dbAStarBreakConnection_s): a halfword count at +2, a pointer at +4 to the pairs of
// node indices, two words each. No retail model has the unit (so its conversion needed no new converter version).
constexpr uint32_t kAStarBreak = 14, kAStarBreakCount = 2, kAStarBreakPairs = 4, kAStarBreakPairBytes = 8;
constexpr uint32_t kMaxAStarBreakPairs = 1u << 16;
// Volumes: a count and the cull radius, then records of their own size (0 for the last): u8 type, u8 size, i16 switch,
// u32 surface mask, i16 joint, u16 surface flags, u8 surface type, three spare bytes, then by type a sphere's radius and
// centre or a cylinder's radius, height, base and axis.
constexpr uint32_t kVolumeCullRadius = 4, kVolumeFirst = 8, kVolumeSize = 1, kVolumeSwitch = 2, kVolumeSurfaceMask = 4;
constexpr uint32_t kVolumeJoint = 8, kVolumeSurfaceFlags = 10, kVolumeSurfaceType = 12, kVolumeRadius = 16, kVolumeCentre = 20, kVolumeHeight = 20, kVolumeBase = 24, kVolumeAxis = 36;
constexpr uint8_t kVolumeSphere = 0, kVolumeCylinder = 1, kVolumeSphereWithMaterial = 3;
constexpr uint32_t kVolumeSphereBytes = 32, kVolumeCylinderBytes = 48, kVolumeMaterial = 32, kVolumeMaterialBytes = 36;
// The extent (64 bytes): the proximity sphere's radius, the bounding sphere, the bounding cylinder and the box.
// The joint map: a joint index (255 for none) by joint reference, 77 references (76 in the older exports).
constexpr uint32_t kJointMapBytes = 77, kJointMapOlderBytes = 76;
// The switches: the count, a byte the readers skip (4 in every model), two spare bytes, a bit per switch.
constexpr uint32_t kSwitchCount = 0, kSwitchUnknown = 1, kSwitchBits = 4;
// The light volumes: their records and count, then a texture unit (count, dbTexture table, asset id table) the records
// name by index. A record is 100 bytes (glModelPointLight_s).
constexpr uint32_t kLightRecords = 0, kLightCount = 4, kLightTextures = 8, kLightTextureHeaders = 12, kLightTextureAids = 16, kLightBytes = 100;
constexpr uint32_t kLightType = 0, kLightPosition = 4, kLightRadius = 16, kLightColour = 20, kLightJoint = 36, kLightDirection = 40, kLightUp = 52, kLightFov = 64;
constexpr uint32_t kLightAttenuation = 68, kLightIsMain = 72, kLightColourTexture = 76, kLightNoiseTexture = 80, kLightKeys = 84, kLightKeyCount = 88, kLightDuration = 92, kLightTimestep = 96;
// The A* grid (dbAStar_s): its sides in nodes, the cell size and a pointer to its nodes, width * height records of 16
// bytes: the position, a word the game never reads and the node's flags word (dbAStarNode_s).
constexpr uint32_t kAStarWidth = 0, kAStarHeight = 4, kAStarCell = 8, kAStarNodes = 12, kAStarNodeBytes = 16, kAStarNodeWord = 12, kAStarNodeFlags = 14;
constexpr uint32_t kMaxAStarNodes = 1u << 20;
// The triangle hits (dbTriHit_s): the count of units, a position array (its count and pointer; 12 byte positions), then
// the units, each starting with its type, its surface mask and its bytes to the next one. The garden backgrounds have
// the cubes (dbTriHitBanjoCubes_s): the lowest and highest cell, the cells in a row and in a layer, their count, a
// cell's size and the origin, then a count and a pointer a cell to its triangles. The other type is a joint's
// (dbTriHitJoint_s): a count and a pointer to its triangles, then the joint they move with. A triangle has 20 bytes:
// three positions, the surfaces it is, its group and its surface type.
constexpr uint32_t kTriHits = 6, kTriHitPositionCount = 8, kTriHitPositions = 12, kTriHitFirst = 16, kTriHitPositionBytes = 12;
constexpr uint32_t kTriHitUnitSurfaceMask = 4, kTriHitUnitSize = 8, kTriHitCubesType = 1, kTriHitJointType = 2;
constexpr uint32_t kTriHitJointTriangles = 16, kTriHitJoint = 24;
constexpr uint32_t kCubesLow = 16, kCubesHigh = 28, kCubesRow = 40, kCubesLayer = 44, kCubesCount = 48, kCubesCellSize = 52, kCubesOrigin = 56, kCubesCells = 68, kCubesCellBytes = 8;
constexpr uint32_t kTriHitPrimBytes = 20, kTriHitPrimSurfaceMask = 12, kTriHitPrimGroup = 16, kTriHitPrimSurfaceType = 17;
// The mould (dbMoldGeometry_s): its vertices (a position and a value) and their count, its triangles (three vertices and
// a layer) and their count, then its bounds.
constexpr uint32_t kMould = 19, kMouldVertices = 0, kMouldVertexCount = 4, kMouldTriangles = 8, kMouldTriangleCount = 12, kMouldMin = 16, kMouldMax = 28;
constexpr uint32_t kMouldVertexBytes = 16, kMouldTriangleBytes = 16, kMaxMouldList = 1u << 20;
constexpr uint32_t kMaxTriHitUnits = 64, kMaxTriHitPositions = 1u << 22, kMaxTriHitCells = 1u << 20;
}  // namespace unit

// The garden setup (docs/re/terrain_draw.md 2.2): the vertices along a side of the ground (129) and a record per vertex,
// vertex x * 129 + z, of what its fields start as; then the perimeter, long grass and water meshes, a pointer and a
// count each.
namespace garden {
constexpr uint32_t kRowStride = 0, kVertices = 8, kPerimeter = 12, kPerimeterCount = 16, kLongGrass = 20, kLongGrassCount = 24, kWater = 28, kWaterCount = 32;
constexpr uint32_t kMaxRowStride = 1024, kMaxMeshes = 256;
// A vertex record: six floats.
constexpr uint32_t kFieldCount = 6, kVertexBytes = kFieldCount * 4;
constexpr const char* kFieldNames[kFieldCount] = {"height", "undried", "long_grass", "grass", "snow", "sand"};
// A mesh record: its box, its vertices and indices with their counts, then room for the console's buffer headers; a
// perimeter mesh has the name of its texture set behind.
constexpr uint32_t kMeshBytes = 104, kPerimeterMeshBytes = 108, kMeshMin = 0, kMeshMax = 12, kMeshVertices = 24, kMeshVertexCount = 28, kMeshIndices = 32, kMeshIndexCount = 36, kMeshSetName = 104;
// An element of a mesh's vertex: its name in the glb, the Xenos format and what the mesh's vertex declaration says of it
// (docs/re/terrain_draw.md 2.3). A swizzle is octal, the first component in the lowest digit.
struct Element {
  const char* name;
  uint8_t format;
  bool is_signed;
  uint32_t offset;
  uint32_t components;
  uint16_t swizzle;
};
constexpr uint8_t kFormatFloat1 = 36, kFormatFloat3 = 57, kFormatHalf2 = 31, kFormatDec3 = 7, kFormatByte4 = 6;
constexpr uint16_t kXyzw = 03210, kZyxw = 03012;
constexpr Element kPerimeterElements[] = {{"position", kFormatFloat3, true, 0, 3, kXyzw}, {"normal", kFormatDec3, true, 12, 3, kXyzw}, {"binormal", kFormatDec3, true, 16, 3, kXyzw}, {"tangent", kFormatDec3, true, 20, 3, kXyzw}, {"texcoord0", kFormatFloat1, true, 24, 1, kXyzw}, {"texcoord1", kFormatFloat1, true, 28, 1, kXyzw}, {"texcoord2", kFormatHalf2, true, 32, 2, kXyzw}, {"colour", kFormatByte4, false, 36, 4, kZyxw}};
constexpr uint32_t kPerimeterStride = 40;
constexpr Element kLongGrassElements[] = {{"position", kFormatFloat3, true, 0, 3, kXyzw}, {"normal", kFormatDec3, true, 12, 3, kXyzw}, {"texcoord0", kFormatByte4, false, 16, 4, kXyzw}, {"texcoord1", kFormatHalf2, true, 20, 2, kXyzw}};
constexpr uint32_t kLongGrassStride = 24;
constexpr Element kWaterElements[] = {{"position", kFormatFloat3, true, 0, 3, kXyzw}};
constexpr uint32_t kWaterStride = 12;
}  // namespace garden

// The vertex path (the beta PDB's dbVertexPath_s, 44 bytes): its version, then a pointer and a count each for the
// nodes, the paths and the node index lists of the entry, exit and event points.
namespace vp {
constexpr uint32_t kVersion = 0, kNodes = 4, kNodeCount = 8, kPaths = 12, kPathCount = 16, kEntryPoints = 20, kEntryCount = 24;
constexpr uint32_t kExitPoints = 28, kExitCount = 32, kEventPoints = 36, kEventCount = 40;
// dbVertexPathNode_s, 60 bytes: type, pathType, size, tier, pathId, eventId, two bytes of padding (left as the export's
// memory held them, often not 0; not installed), pos, normal, the two distanceToDest, the connected node pointer list
// and its size, the tier transition node pointer.
constexpr uint32_t kNodeBytes = 60, kNodeType = 0, kNodePathType = 4, kNodeSize = 8, kNodeTier = 12, kNodePathId = 14, kNodeEventId = 16;
constexpr uint32_t kNodePos = 20, kNodeNormal = 32, kNodeDistance = 44, kNodeConnected = 48, kNodeConnectedCount = 52, kNodeTierTransition = 56;
// dbVertexPathInfo_s, 20 bytes: mayaPathId, pathType, pathSize, numPerchPoints, tier, numEntryPoints, numExitPoints.
constexpr uint32_t kPathBytes = 20, kPathMayaId = 0, kPathType = 4, kPathSize = 8, kPathPerchPoints = 12, kPathTier = 14, kPathEntryPoints = 16, kPathExitPoints = 18;
// The names of dbVertexPathNodeType_e, dbVertexPathType_e and dbVertexPathSize_e (game/db/db_types.h has the same).
constexpr const char* kNodeTypeNames[] = {"Null", "TierEntryPoint", "IntermediatePoint", "TierExitPoint", "EventPoint"};
constexpr const char* kPathTypeNames[] = {"None", "ClimbPath", "WalkIntoHome", "WalkPath", "FlyIntoHome", "FlyToPerch", "WalkToEggWaiting", "WalkToEgg", "FlyToPerimeter", "PerchToPerimeter", "PerchToPerch", "StorkHome", "WalkOutOfHome", "FlyOutOfHome"};
constexpr const char* kSizeNames[] = {"Small", "Medium", "Large"};
constexpr uint32_t kMaxNodes = 65536;
}  // namespace vp

constexpr uint32_t kGltfTriangles = 4, kGltfTriangleStrip = 5;
constexpr uint32_t kMaxUnits = 4096, kMaxTextureSlots = 4096;

// The passes a draw node is walked in (its pass mask, and its parents'): the colour passes the game draws models in,
// opaque, transparent and transparent late, in the order a viewer's material is taken from them (glTF materials).
constexpr uint8_t kAllPasses = 0xFF;
constexpr uint8_t kColourPasses[] = {0x1, 0x2, 0x4};
constexpr uint8_t kOpaquePass = 0x1;
// ndGeometry_s.flags: the geometry is drawn without culling.
constexpr uint32_t kGeometryDoubleSided = 0x1;
// The techniques a viewer's material is taken from, in preference: the garden's, the plain one, the single shadow's;
// then any other lit technique ("default..."), in the model's order.
constexpr std::string_view kViewerTechniques[] = {"defaultwithdualshadowmapping", "default", "defaultwithshadowmapping"};
constexpr std::string_view kLitTechniquePrefix = "default";

// Where a model's scene graph sits in its .data: the unit of id 0 in its unit table ({u32 id, pointer} each).
std::optional<uint32_t> FindScenegraph(const AssetReader& r) {
  const std::optional<uint32_t> units = r.DataPointer(kModelUnits);
  std::optional<uint32_t> scenegraph;
  for (uint32_t i = 0; units && i < r.U32(kModelUnitCount) && i < kMaxUnits; ++i) {
    const std::optional<uint32_t> at = r.DataPointer(*units + i * kUnitBytes + 4);
    if (r.U32(*units + i * kUnitBytes) == kUnitScenegraph && at) scenegraph = at;
  }
  return scenegraph;
}

// The scene graph's texture slots. A slot holds a dbTexture of the model's own caff (another asset's .data, which the
// headers table points at) or names a shared texture in the asset id table ("aid_texture_pinata_shared_0433c7b0"); the
// mapping table, parallel to the slots, gives each slot's name.
std::vector<TextureSlot> ReadSlots(const Caff& caff, const AssetReader& r, uint32_t s) {
  const uint32_t count = r.U32(s + sg::kNumTextures);
  const std::optional<uint32_t> headers = r.DataPointer(s + sg::kTextureHeaders);
  const std::optional<uint32_t> aids = r.DataPointer(s + sg::kTextureAssetIds);
  const std::optional<uint32_t> names = r.DataPointer(s + sg::kTextureMapping);
  const uint32_t name_count = r.U32(s + sg::kTextureMappingSize);
  std::vector<TextureSlot> slots;
  for (uint32_t i = 0; i < count && i < kMaxTextureSlots; ++i) {
    TextureSlot slot;
    if (names && i < name_count) slot.name = r.StringAt(*names + i * 4);
    if (headers) {
      if (const std::optional<AssetReader::Target> header = r.Pointer(*headers + i * 4)) slot.inner = caff.sections[header->section - 1].asset;
    }
    if (aids) slot.shared = r.StringAt(*aids + i * 4);
    slots.push_back(std::move(slot));
  }
  return slots;
}

std::string Octal(uint16_t swizzle) { return std::format("{:04o}", swizzle); }

bool SameName(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

// The model's techniques a viewer's material is taken from, by index, in the order kViewerTechniques prefers, then the
// other lit ones in the model's order.
std::vector<uint32_t> ViewerTechniques(const std::vector<std::string>& names) {
  std::vector<uint32_t> order;
  for (const std::string_view wanted : kViewerTechniques) {
    for (uint32_t i = 0; i < names.size(); ++i) {
      if (SameName(names[i], wanted) && std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
    }
  }
  for (uint32_t i = 0; i < names.size(); ++i) {
    const bool lit = names[i].size() >= kLitTechniquePrefix.size() && SameName(std::string_view(names[i]).substr(0, kLitTechniquePrefix.size()), kLitTechniquePrefix);
    if (lit && std::find(order.begin(), order.end(), i) == order.end()) order.push_back(i);
  }
  return order;
}

// One element of a vertex buffer's stream 0, decoded once for every technique that fetches it.
struct ElementKey {
  uint32_t offset_dwords = 0;
  uint8_t format = 0;
  bool is_signed = false;
  bool is_integer = false;
  auto operator<=>(const ElementKey&) const = default;
};

struct ShaderRecord {
  std::optional<xenos::ShaderInfo> info;
  std::string problem;
};

// A stream 0 element of a vertex buffer as decoded: its raw components as float, vertex after vertex.
struct DecodedElement {
  uint32_t components = 0;
  std::vector<float> values;
};

struct VertexBufferRecord {
  uint32_t node = 0;
  uint32_t vertex_count = 0;
  std::map<std::string, uint32_t> attributes;  // glTF attribute name to accessor
  std::vector<uint32_t> targets;                // morph target accessors
  std::vector<std::string> target_names;
  std::map<std::pair<uint8_t, uint8_t>, DecodedElement> elements;  // by usage and usage index, for the viewers' attributes
};

// The draw state the game's walk leaves in one pass (meLinearRender's): the last vertex shader, vertex buffer, pixel
// shader and shader params node walked in it, the shaders and params by their place in the .data, the buffer by node.
struct DrawState {
  std::optional<uint32_t> vertex_shader;
  std::optional<uint32_t> vertex_buffer;
  std::optional<uint32_t> pixel_shader;
  std::optional<uint32_t> shader_params;
};

// What a viewer's attribute is read as: a UV set's first two components, or a normal's three, normalised.
enum class ViewerAttribute : uint8_t { kUv, kNormal };

// The shaders a viewer's material is taken from: the material table's entries of a technique's two shaders, and the
// vertex shader as read (its fetches' swizzles).
struct ViewerShaders {
  const VertexMaterial* vertex = nullptr;
  const PixelMaterial* pixel = nullptr;
  const xenos::ShaderInfo* vertex_shader = nullptr;
};

class ModelConverter {
 public:
  ModelConverter(const Caff& caff, const TextureOwner& owner, const TextureLookup& textures, const MaterialTable& materials, SharedTexturePngs* shared_pngs) : caff_(caff), r_(caff, 0), owner_(owner), textures_(textures), materials_(materials), shared_pngs_(shared_pngs) {}

  ConvertedModel Run();

 private:
  void Warn(std::string text);
  std::span<const uint8_t> Target(const AssetReader::Target& target, uint64_t bytes) const;
  std::vector<std::string> StringArray(uint32_t pointer_slot, uint32_t count) const;
  nlohmann::json Floats(uint32_t at, uint32_t count) const;
  nlohmann::json MembraneUnits(uint32_t scenegraph);

  uint32_t Visit(uint32_t at, int depth, uint8_t passes);
  void UpdateDrawStates(uint8_t type, uint32_t at, uint32_t index, uint8_t passes);
  void VertexShaderNode(uint32_t at, nlohmann::json& node);
  void VertexBufferNode(uint32_t at, nlohmann::json& node, uint32_t index);
  void PixelShaderNode(uint32_t at, nlohmann::json& node);
  void ShaderParamsNode(uint32_t at, nlohmann::json& node);
  void RigidIndexNode(uint32_t at, nlohmann::json& node);
  void GeometryNode(uint32_t at, nlohmann::json& node, bool fur, uint8_t passes);
  void ViewerMaterial(uint32_t flags, uint8_t passes, const VertexBufferRecord& buffer, nlohmann::json& primitive);
  std::optional<ViewerShaders> ViewerTechnique(const DrawState& state);
  std::vector<SamplerLayer> SamplerLayers(uint32_t params) const;
  bool ViewerAttributes(const VertexBufferRecord& buffer, const ViewerShaders& shaders, const DrawMaterial& material, nlohmann::json& attributes);
  PngBytes ViewerPng(const std::string& texture);
  std::optional<uint64_t> TechniqueHash(uint32_t node, uint32_t technique, bool vertex);
  std::optional<uint32_t> ViewerAccessor(const VertexBufferRecord& buffer, const xenos::ShaderInfo& shader, const MaterialVertexInput& input, ViewerAttribute kind);
  const ShaderRecord& Shader(uint32_t technique_slot, uint32_t object_bytes);
  std::optional<uint32_t> IndexList(const AssetReader::Target& target, uint32_t count, bool* out_of_range, uint32_t vertex_count);
  nlohmann::json CullTree(uint32_t at, int depth);
  void ModelTables(uint32_t scenegraph, nlohmann::json& ext);
  nlohmann::json UnitList();
  void Unit(uint32_t id, uint32_t at, uint32_t bytes, nlohmann::json& unit);
  nlohmann::json Locators(uint32_t at);
  nlohmann::json Volumes(uint32_t at, uint32_t bytes);
  nlohmann::json Extent(uint32_t at);
  nlohmann::json JointMap(uint32_t at, uint32_t bytes);
  nlohmann::json Switches(uint32_t at, uint32_t bytes);
  nlohmann::json Lights(uint32_t at);
  nlohmann::json AStar(uint32_t at);
  nlohmann::json AStarBreak(uint32_t at);
  nlohmann::json Mould(uint32_t at);
  nlohmann::json TriangleHits(uint32_t at);
  nlohmann::json TriangleHitCubes(uint32_t at, uint32_t positions);
  nlohmann::json TriangleHitJoint(uint32_t at, uint32_t positions);
  // The triangles of a triangle hits unit: three positions, the surfaces, the group and the surface type of each.
  struct HitTriangles {
    std::vector<uint32_t> corners;
    std::vector<uint32_t> surface_masks;
    std::vector<uint16_t> groups;
    std::vector<uint16_t> surface_types;
  };
  bool AddHitTriangles(uint32_t entry, uint32_t positions, HitTriangles& triangles);
  void PutHitTriangles(const HitTriangles& triangles, nlohmann::json& unit);
  nlohmann::json GardenSetup(uint32_t at);
  nlohmann::json GardenMeshes(uint32_t list, uint32_t count_at, uint32_t record_bytes, std::span<const garden::Element> elements, uint32_t stride, uint32_t index_bytes, const char* what);
  nlohmann::json VertexPath(uint32_t at);
  nlohmann::json VertexPathName(uint32_t value, std::span<const char* const> names, const char* what, uint32_t node);
  int32_t VertexPathNodeIndex(uint32_t slot, uint32_t nodes, uint32_t count, const char* what, uint32_t node);
  nlohmann::json VertexPathIndexList(uint32_t slot, uint32_t count, uint32_t nodes, const char* what);
  nlohmann::json TextureEntry(const std::optional<uint32_t>& inner, const std::string& shared, const std::string& file, const char* where, size_t index);

  const Caff& caff_;
  AssetReader r_;
  const TextureOwner& owner_;
  const TextureLookup& textures_;
  const MaterialTable& materials_;
  SharedTexturePngs* shared_pngs_;  // null when the model is to embed none
  GlbWriter glb_;
  ModelFacts facts_;
  std::vector<nlohmann::json> nodes_;
  uint32_t current_ = 0;  // the node being read, for warnings
  std::unordered_set<uint32_t> visited_;
  std::unordered_map<uint32_t, ShaderRecord> shaders_;  // by technique slot
  std::set<uint64_t> hashes_;
  std::vector<std::vector<std::string>> blend_units_;
  nlohmann::json meshes_ = nlohmann::json::array();
  // The walk's running state, as meLinearRender keeps it: the last vertex shader, vertex buffer, palette and params.
  std::optional<uint32_t> vertex_shader_at_;
  std::optional<uint32_t> vertex_buffer_;
  std::map<uint32_t, VertexBufferRecord> vertex_buffers_;  // by node index
  // For the viewers' glTF materials: each colour pass's draw state, the techniques to take them from in preference,
  // the materials, and the attributes made for them (by vertex buffer node, usage, usage index, swizzle and kind).
  std::array<DrawState, std::size(kColourPasses)> draw_states_;
  std::vector<uint32_t> viewer_techniques_;
  std::optional<GltfMaterials> gltf_materials_;
  std::map<std::tuple<uint32_t, uint8_t, uint8_t, uint16_t, ViewerAttribute>, uint32_t> viewer_accessors_;
  std::optional<std::map<std::string, PngBytes>> private_pngs_;  // the PNGs of the model's own textures, by asset name, made at first use
};

void ModelConverter::Warn(std::string text) {
  ++facts_.warnings;
  if (facts_.warning_text.size() < kWarningsKept) facts_.warning_text.push_back(std::move(text));
}

std::span<const uint8_t> ModelConverter::Target(const AssetReader::Target& target, uint64_t bytes) const {
  const std::span<const uint8_t> section = r_.Section(target.section);
  if (target.offset > section.size() || bytes > section.size() - target.offset) return {};
  return section.subspan(target.offset, bytes);
}

std::vector<std::string> ModelConverter::StringArray(uint32_t pointer_slot, uint32_t count) const {
  std::vector<std::string> out;
  const std::optional<uint32_t> array = r_.DataPointer(pointer_slot);
  for (uint32_t i = 0; array && i < count && i < 65536; ++i) out.push_back(r_.StringAt(*array + i * 4));
  return out;
}

nlohmann::json ModelConverter::Floats(uint32_t at, uint32_t count) const {
  std::vector<float> values;
  for (uint32_t i = 0; i < count; ++i) values.push_back(r_.F32(at + i * 4));
  return values;
}

const ShaderRecord& ModelConverter::Shader(uint32_t slot, uint32_t object_bytes) {
  auto found = shaders_.find(slot);
  if (found != shaders_.end()) return found->second;
  ShaderRecord& record = shaders_[slot];
  const std::optional<uint32_t> object = r_.DataPointer(slot);
  const std::optional<AssetReader::Target> physical = r_.Pointer(slot + 4);
  if (!object) return record;  // an unused technique
  if (!physical) {
    record.problem = "its microcode pointer is not relocated";
    return record;
  }
  const uint32_t container = *object + object_bytes;
  const std::span<const uint8_t> header = container < r_.data().size() ? r_.data().subspan(container) : std::span<const uint8_t>();
  const std::span<const uint8_t> section = r_.Section(physical->section);
  const std::span<const uint8_t> code = physical->offset < section.size() ? section.subspan(physical->offset) : std::span<const uint8_t>();
  record.info = xenos::ReadShader(header, code, &record.problem);
  if (record.info) hashes_.insert(record.info->hash);
  return record;
}

void ModelConverter::VertexShaderNode(uint32_t at, nlohmann::json& node) {
  vertex_shader_at_ = at;
  node["texcoord_sets"] = r_.U8(at + vs::kTexcoordSets);
  node["skinning_influences"] = r_.U8(at + vs::kSkinning);
  node["blend_shapes"] = r_.U8(at + vs::kBlendShapes);
  node["flags"] = r_.U16(at + vs::kFlags);
  const uint32_t count = r_.U32(at + vs::kTechniqueCount);
  const std::optional<uint32_t> table = r_.DataPointer(at + vs::kTechniques);
  nlohmann::json techniques = nlohmann::json::array();
  for (uint32_t t = 0; table && t < count && t < 16; ++t) {
    const ShaderRecord& shader = Shader(*table + t * vs::kTechniqueBytes, kVertexObjectBytes);
    if (!shader.info) {
      if (!shader.problem.empty()) Warn(std::format("vertex shader node {} technique {}: {}", current_, t, shader.problem));
      techniques.push_back(nullptr);
      continue;
    }
    nlohmann::json inputs = nlohmann::json::array();
    for (const VertexFetch& f : shader.info->fetches) {
      nlohmann::json input = {{"usage", xenos::UsageName(f.usage)}, {"usage_index", f.usage_index}, {"stream", f.Stream()}, {"offset_dwords", f.offset_dwords}, {"stride_dwords", f.stride_dwords}, {"format", f.format}, {"signed", f.is_signed}, {"integer", f.is_integer}, {"exp_adjust", f.exp_adjust}, {"swizzle", Octal(f.swizzle)}};
      if (!f.other_swizzles.empty()) {
        nlohmann::json others = nlohmann::json::array();
        for (const uint16_t s : f.other_swizzles) others.push_back(Octal(s));
        input["other_swizzles"] = others;
      }
      if (f.exp_adjust != 0) Warn(std::format("vertex shader {} fetches with exp_adjust {}", xenos::HashText(shader.info->hash), f.exp_adjust));
      inputs.push_back(std::move(input));
    }
    techniques.push_back({{"hash", xenos::HashText(shader.info->hash)}, {"pairing", shader.info->declaration_order ? "declaration_order" : "container"}, {"inputs", std::move(inputs)}});
    ++facts_.techniques;
  }
  node["techniques"] = std::move(techniques);
}

void ModelConverter::VertexBufferNode(uint32_t at, nlohmann::json& node, uint32_t index) {
  vertex_buffer_ = index;
  VertexBufferRecord& record = vertex_buffers_[index];
  record.node = index;
  record.vertex_count = uint32_t(std::max(r_.I32(at + vb::kVertexCount), 0));
  const uint8_t stream_count = r_.U8(at + vb::kStreamCount);
  const uint8_t blend_unit = r_.U8(at + vb::kBlendUnit);
  const uint8_t blend_influences = r_.U8(at + vb::kBlendInfluences);
  const float blend_scale = r_.F32(at + vb::kBlendScale);
  node["dynamic"] = r_.U8(at + vb::kDynamic);
  node["vertex_count"] = record.vertex_count;
  node["blend_unit"] = blend_unit;
  node["blend_influences"] = blend_influences;
  node["blend_scale"] = blend_scale;
  ++facts_.vertex_buffers;
  facts_.vertices += record.vertex_count;

  struct Stream {
    std::optional<AssetReader::Target> data;
    uint32_t size = 0;
    uint32_t stride = 0;
  };
  std::vector<Stream> streams;
  const std::optional<uint32_t> table = r_.DataPointer(at + vb::kStreams);
  nlohmann::json stream_json = nlohmann::json::array();
  for (uint32_t s = 0; table && s < stream_count; ++s) {
    const uint32_t entry = *table + s * vb::kStreamBytes;
    Stream stream{r_.Pointer(entry + vb::kStreamData), r_.U32(entry + vb::kStreamSize), r_.U16(entry + vb::kStreamStride)};
    nlohmann::json j = {{"size", stream.size}, {"stride", stream.stride}};
    if (stream.data) j["source"] = {{"section", stream.data->section}, {"offset", stream.data->offset}};
    stream_json.push_back(std::move(j));
    streams.push_back(stream);
  }
  node["streams"] = std::move(stream_json);
  if (!vertex_shader_at_) {
    Warn(std::format("vertex buffer node {} has no vertex shader before it", index));
    return;
  }
  if (streams.empty() || !streams[0].data || record.vertex_count == 0) {
    Warn(std::format("vertex buffer node {} has no stream 0 data", index));
    return;
  }

  // Every stream 0 element the vertex shader's techniques fetch, in technique order, and the stream 1 element the blend
  // shape targets are read with.
  std::map<ElementKey, VertexFetch> elements;
  std::vector<ElementKey> order;
  std::optional<VertexFetch> target_element;
  const uint32_t count = r_.U32(*vertex_shader_at_ + vs::kTechniqueCount);
  const std::optional<uint32_t> techniques = r_.DataPointer(*vertex_shader_at_ + vs::kTechniques);
  for (uint32_t t = 0; techniques && t < count && t < 16; ++t) {
    const ShaderRecord& shader = Shader(*techniques + t * vs::kTechniqueBytes, kVertexObjectBytes);
    if (!shader.info) continue;
    for (const VertexFetch& f : shader.info->fetches) {
      if (f.Stream() == 1 && !target_element) target_element = f;
      if (f.Stream() != 0) continue;
      const ElementKey key{f.offset_dwords, f.format, f.is_signed, f.is_integer};
      if (elements.emplace(key, f).second) order.push_back(key);
    }
  }
  const uint32_t stride = streams[0].stride;
  const std::span<const uint8_t> bytes = Target(*streams[0].data, uint64_t(record.vertex_count) * stride);
  if (bytes.empty() || stride == 0) {
    Warn(std::format("vertex buffer node {}: {} vertices of {} bytes run past their section", index, record.vertex_count, stride));
    return;
  }

  std::set<std::string> names;
  nlohmann::json element_json = nlohmann::json::array();
  for (const ElementKey& key : order) {
    const VertexFetch& f = elements[key];
    const uint32_t components = xenos::FormatComponents(f.format);
    if (components == 0) {
      Warn(std::format("vertex buffer node {}: format {} is not decoded", index, f.format));
      continue;
    }
    if (key.offset_dwords * 4 + xenos::FormatBytes(f.format) > stride) {
      Warn(std::format("vertex buffer node {}: an element at dword {} runs past the {} byte vertex", index, key.offset_dwords, stride));
      continue;
    }
    if (f.stride_dwords * 4 != stride) Warn(std::format("vertex buffer node {}: the stream's stride is {}, the fetch's {}", index, stride, f.stride_dwords * 4));
    std::vector<float> values(size_t(record.vertex_count) * components);
    float raw[4];
    for (uint32_t v = 0; v < record.vertex_count; ++v) {
      xenos::DecodeRaw(f, bytes.data() + size_t(v) * stride + key.offset_dwords * 4, raw);
      std::copy(raw, raw + components, values.begin() + size_t(v) * components);
    }
    // POSITION0 as stored (three floats, xyz in order) is glTF's POSITION; every other element a custom attribute.
    const bool position = f.usage == uint8_t(xenos::Usage::kPosition) && f.usage_index == 0 && f.format == 57 && (f.swizzle & 0777) == 0210;
    std::string name = position ? "POSITION" : std::format("_{}{}", xenos::UsageName(f.usage), f.usage_index);
    if (names.contains(name)) name += std::format("_AT{}", key.offset_dwords);
    names.insert(name);
    const uint32_t accessor = glb_.Floats(values, components, kGltfArrayBuffer, position);
    // Only POSITION goes on the glTF primitive as it is: the other elements' roles (UV set, bone indices, colour...) are
    // the material table's, and some tools mishandle several custom attributes of different widths (Blender 5.1's
    // importer pairs them up in set order). The extension lists every element's accessor; the viewers' material adds
    // the normal and the UV sets its textures read, made from these by their roles (ViewerMaterial).
    if (position) record.attributes[name] = accessor;
    record.elements.try_emplace({f.usage, f.usage_index}, DecodedElement{components, std::move(values)});
    element_json.push_back({{"attribute", name}, {"accessor", accessor}, {"offset_dwords", key.offset_dwords}, {"format", key.format}, {"signed", key.is_signed}, {"integer", key.is_integer}, {"components", components}});
  }
  node["elements"] = std::move(element_json);

  // Blend shape targets: streams 1 on, each the stream 1 element (or, without one, the declaration's UDEC3 or FLOAT3)
  // decoded and turned into a delta as the renderer does: raw * (scale / 1022) + scale * -0.5. Stream 1 + t is target t
  // of the node's blend shape unit, and the unit may have more targets than the node has influences (a pinata's face:
  // nine expressions, four drawn at once); the draw binds the heaviest of them (scenegraphInstSortBlendshapes), so
  // every target is converted.
  if (blend_influences && blend_unit != vb::kNoBlendUnit) {
    VertexFetch element;
    if (target_element) {
      element = *target_element;
    } else {
      const bool packed = (r_.U16(*vertex_shader_at_ + vs::kFlags) & vs::kFlagPackedBlendShape) != 0;
      element.format = packed ? 7 : 57;
      element.is_integer = true;
      element.swizzle = 05210;
    }
    const float scale = blend_scale / 1022.0f;
    const float bias = blend_scale * -0.5f;
    const std::vector<std::string>& names_of_unit = blend_unit < blend_units_.size() ? blend_units_[blend_unit] : std::vector<std::string>();
    nlohmann::json targets = nlohmann::json::array();
    if (streams.size() != names_of_unit.size() + 1) {
      Warn(std::format("vertex buffer node {}: {} blend shape streams for the {} targets of unit {}", index, streams.size() - 1, names_of_unit.size(), blend_unit));
    }
    for (uint32_t k = 0; k + 1 < streams.size(); ++k) {
      const Stream& stream = streams[k + 1];
      const uint32_t target_stride = stream.stride ? stream.stride : (record.vertex_count ? stream.size / record.vertex_count : 0);
      const std::span<const uint8_t> target_bytes = stream.data && target_stride ? Target(*stream.data, uint64_t(record.vertex_count) * target_stride) : std::span<const uint8_t>();
      if (target_bytes.empty()) {
        Warn(std::format("vertex buffer node {}: blend shape stream {} is missing", index, k + 1));
        continue;
      }
      std::vector<float> deltas(size_t(record.vertex_count) * 3);
      float raw[4], value[4];
      for (uint32_t v = 0; v < record.vertex_count; ++v) {
        xenos::DecodeRaw(element, target_bytes.data() + size_t(v) * target_stride + element.offset_dwords * 4, raw);
        xenos::ApplySwizzle(raw, element.swizzle, value);
        for (int c = 0; c < 3; ++c) deltas[size_t(v) * 3 + c] = value[c] * scale + bias;
      }
      const uint32_t accessor = glb_.Floats(deltas, 3, kGltfArrayBuffer, true);
      record.targets.push_back(accessor);
      record.target_names.push_back(k < names_of_unit.size() ? names_of_unit[k] : std::format("target{}", k));
      targets.push_back({{"accessor", accessor}, {"name", record.target_names.back()}, {"stream", k + 1}});
      ++facts_.morph_targets;
    }
    node["targets"] = std::move(targets);
    node["target_element"] = {{"format", element.format}, {"signed", element.is_signed}, {"integer", element.is_integer}, {"offset_dwords", element.offset_dwords}, {"swizzle", Octal(element.swizzle)}, {"from_shader", bool(target_element)}};
  }
}

void ModelConverter::PixelShaderNode(uint32_t at, nlohmann::json& node) {
  node["flags"] = r_.U16(at + ps::kFlags);
  const uint32_t count = r_.U16(at + ps::kTechniqueCount);
  const std::optional<uint32_t> table = r_.DataPointer(at + ps::kTechniques);
  nlohmann::json techniques = nlohmann::json::array();
  for (uint32_t t = 0; table && t < count && t < 16; ++t) {
    const ShaderRecord& shader = Shader(*table + t * ps::kTechniqueBytes, kPixelObjectBytes);
    if (!shader.info) {
      if (!shader.problem.empty()) Warn(std::format("pixel shader node {} technique {}: {}", current_, t, shader.problem));
      techniques.push_back(nullptr);
      continue;
    }
    techniques.push_back({{"hash", xenos::HashText(shader.info->hash)}});
    ++facts_.techniques;
  }
  node["techniques"] = std::move(techniques);
}

void ModelConverter::ShaderParamsNode(uint32_t at, nlohmann::json& node) {
  const uint8_t layer_count = r_.U8(at + sp::kLayerCount);
  const uint8_t displacement_count = r_.U8(at + sp::kColourDisplacementCount);
  const uint8_t uv_count = r_.U8(at + sp::kUvAnimationCount);
  node["grayscale_cutoff"] = r_.U8(at + sp::kGrayscaleCutoff);
  node["flags"] = r_.U16(at + sp::kFlags);
  node["colour_displacement_registers"] = {r_.U8(at + sp::kOffsetRegister), r_.U8(at + sp::kGainRegister), r_.U8(at + sp::kVelvetGainRegister)};
  node["parallax"] = {r_.F32(at + sp::kParallaxScale), r_.F32(at + sp::kParallaxBias)};
  node["alpha_to_coverage"] = r_.U8(at + sp::kAlphaToCoverage);
  node["perturbation_scale_half"] = r_.U16(at + sp::kPerturbationScale);
  nlohmann::json layers = nlohmann::json::array();
  if (const std::optional<uint32_t> table = r_.DataPointer(at + sp::kLayers)) {
    for (uint32_t i = 0; i < layer_count; ++i) layers.push_back({{"texture", r_.U16(*table + i * sp::kLayerBytes)}, {"flags", r_.U16(*table + i * sp::kLayerBytes + 2)}});
  }
  node["layers"] = std::move(layers);
  nlohmann::json displacement = nlohmann::json::array();
  if (const std::optional<uint32_t> table = r_.DataPointer(at + sp::kColourDisplacement)) {
    for (uint32_t i = 0; i < displacement_count; ++i) displacement.push_back(Floats(*table + i * sp::kColourDisplacementBytes, 9));
  }
  node["colour_displacement"] = std::move(displacement);
  nlohmann::json uv = nlohmann::json::array();
  if (const std::optional<uint32_t> table = r_.DataPointer(at + sp::kUvAnimation)) {
    for (uint32_t i = 0; i < uv_count; ++i) {
      const uint32_t e = *table + i * sp::kUvAnimationBytes;
      uv.push_back({{"scroll_u", r_.F32(e)}, {"scroll_v", r_.F32(e + 4)}, {"rotation", r_.F32(e + 8)}, {"a", r_.F32(e + 12)}, {"b", r_.F32(e + 16)}, {"register", r_.U32(e + 20)}});
    }
  }
  node["uv_animation"] = std::move(uv);
}

void ModelConverter::RigidIndexNode(uint32_t at, nlohmann::json& node) {
  const uint16_t count = r_.U16(at + ri::kCount);
  std::vector<uint16_t> joints;
  if (const std::optional<uint32_t> table = r_.DataPointer(at + ri::kJoints)) {
    for (uint32_t i = 0; i < count; ++i) joints.push_back(r_.U16(*table + i * 2));
  }
  node["joints"] = joints;
}

std::optional<uint32_t> ModelConverter::IndexList(const AssetReader::Target& target, uint32_t count, bool* out_of_range, uint32_t vertex_count) {
  if (count == 0) return std::nullopt;
  const std::span<const uint8_t> bytes = Target(target, uint64_t(count) * 2);
  if (bytes.empty()) {
    Warn(std::format("an index list of {} runs past its section", count));
    return std::nullopt;
  }
  std::vector<uint16_t> indices(count);
  for (uint32_t i = 0; i < count; ++i) {
    indices[i] = LoadBigU16(bytes.data() + i * 2);
    if (indices[i] >= vertex_count) *out_of_range = true;
  }
  facts_.indices += count;
  return glb_.Indices(indices);
}

void ModelConverter::GeometryNode(uint32_t at, nlohmann::json& node, bool fur, uint8_t passes) {
  ++facts_.geometry_nodes;
  const uint8_t primitive = r_.U8(at + geo::kPrimitive);
  const uint32_t flags = r_.U16(at + geo::kFlags);
  node["primitive"] = primitive == geo::kStrip ? "strip" : "list";
  node["index_count"] = r_.U32(at + geo::kIndexCount);
  node["primitives"] = r_.U32(at + geo::kPrimitives);
  node["flags"] = flags;
  node["user_vertex_count"] = r_.U32(at + geo::kUserVertexCount);
  nlohmann::json switches = nlohmann::json::array();
  for (uint32_t i = 0; i < r_.U8(at + geo::kSwitchCount) && i < geo::kMaxSwitches; ++i) switches.push_back({{"id", r_.I16(at + geo::kSwitchIds + i * 2)}, {"value", r_.I16(at + geo::kSwitchValues + i * 2)}});
  node["switches"] = std::move(switches);
  node["centre"] = Floats(at + geo::kCentre, 3);
  node["lod_distances"] = Floats(at + geo::kLodDistances, geo::kLodDistanceCount);
  node["tessellation"] = Floats(at + geo::kTessellation, 2);
  node["tessellation_ramp"] = Floats(at + geo::kTessellationRamp, 4);
  node["shadow_trim"] = r_.U32(at + geo::kShadowTrim);
  if (fur) {
    node["fur"] = {{"base_texture", r_.U16(at + geo::kFurBaseTexture)}, {"shell_normal_texture", r_.U8(at + geo::kFurShellNormal)}, {"shell_texture", r_.U8(at + geo::kFurShell)}, {"hair_length", r_.F32(at + geo::kFurHairLength)}, {"flags", r_.U32(at + geo::kFurFlags)}};
  }

  const VertexBufferRecord* buffer = vertex_buffer_ ? &vertex_buffers_[*vertex_buffer_] : nullptr;
  if (buffer) node["vertex_buffer"] = buffer->node;
  const uint32_t vertex_count = buffer ? buffer->vertex_count : 0;
  bool out_of_range = false;
  std::optional<uint32_t> first_list;
  if (const std::optional<AssetReader::Target> single = r_.Pointer(at + geo::kIndices)) {
    first_list = IndexList(*single, r_.U32(at + geo::kIndexCount), &out_of_range, vertex_count);
    if (first_list) node["indices"] = *first_list;
  } else {
    nlohmann::json lods = nlohmann::json::array();
    for (uint32_t l = 0; l < geo::kLodSlots; ++l) {
      const std::optional<AssetReader::Target> list = r_.Pointer(at + geo::kLodIndices + l * 4);
      const uint16_t count = r_.U16(at + geo::kLodCounts + l * 4);
      if (!list || count == 0) continue;
      const std::optional<uint32_t> accessor = IndexList(*list, count, &out_of_range, vertex_count);
      if (!accessor) continue;
      if (!first_list) first_list = accessor;
      lods.push_back({{"level", l}, {"accessor", *accessor}, {"count", count}, {"shadow_trim", r_.U16(at + geo::kLodTrims + l * 4)}});
    }
    node["lods"] = std::move(lods);
  }
  if (out_of_range) Warn(std::format("geometry node {}: an index list reaches past its {} vertices", current_, vertex_count));

  // The glTF primitive: the vertex buffer's attributes and the first index list.
  if (!buffer || buffer->attributes.empty() || !first_list) return;
  nlohmann::json gltf_primitive = {{"attributes", buffer->attributes}, {"indices", *first_list}, {"mode", primitive == geo::kStrip && r_.Pointer(at + geo::kIndices) ? kGltfTriangleStrip : kGltfTriangles}};
  ViewerMaterial(flags, passes, *buffer, gltf_primitive);
  nlohmann::json mesh = {{"name", std::format("geometry {}", current_)}};
  if (!buffer->targets.empty()) {
    nlohmann::json targets = nlohmann::json::array();
    for (const uint32_t t : buffer->targets) targets.push_back({{"POSITION", t}});
    gltf_primitive["targets"] = std::move(targets);
    mesh["weights"] = std::vector<float>(buffer->targets.size(), 0.0f);
    mesh["extras"] = {{"targetNames", buffer->target_names}};
  }
  mesh["primitives"] = nlohmann::json::array({std::move(gltf_primitive)});
  node["mesh"] = meshes_.size();
  meshes_.push_back(std::move(mesh));
}

// `passes` are the passes the node's parent is walked in; the root's children are walked from (scenegraphDrawRender
// starts at them), so the root's own pass mask leaves out nothing.
uint32_t ModelConverter::Visit(uint32_t at, int depth, uint8_t passes) {
  const uint32_t index = uint32_t(nodes_.size());
  current_ = index;
  nodes_.emplace_back();
  ++facts_.draw_nodes;
  const uint8_t type = r_.U8(at + kNodeType);
  const uint8_t pass_mask = r_.U8(at + kNodePassMask);
  const uint8_t walked = depth == 0 ? passes : uint8_t(passes & pass_mask);
  nlohmann::json node = {{"type", type < std::size(kNodeNames) ? kNodeNames[type] : "unknown"}, {"pass_mask", pass_mask}, {"id", r_.U16(at + kNodeId)}};
  UpdateDrawStates(type, at, index, walked);
  switch (type) {
    case kGroup: break;
    case kVertexShader: VertexShaderNode(at, node); break;
    case kVertexBuffer: VertexBufferNode(at, node, index); break;
    case kPixelShader: PixelShaderNode(at, node); break;
    case kShaderParams: ShaderParamsNode(at, node); break;
    case kRigidIndex: RigidIndexNode(at, node); break;
    case kGeometry: GeometryNode(at, node, false, walked); break;
    case kFurGeometry: GeometryNode(at, node, true, walked); break;
    default: Warn(std::format("draw node {} has type {}", index, type)); break;
  }
  // Depth first, as meLinearRender walks: the children, each with its own subtree, in sibling order.
  std::vector<uint32_t> children;
  for (std::optional<uint32_t> child = r_.DataPointer(at + kNodeChild); child && depth < kMaxDepth; child = r_.DataPointer(*child + kNodeSibling)) {
    if (!visited_.insert(*child).second) {
      Warn(std::format("draw node {} is reached twice", *child));
      break;
    }
    children.push_back(Visit(*child, depth + 1, walked));
  }
  node["children"] = children;
  nodes_[index] = std::move(node);
  return index;
}

// The draw state of each colour pass the node is walked in, as the game's walk sets it on the way down and keeps it for
// the nodes after (the state of a pass is never reset within a model's walk).
void ModelConverter::UpdateDrawStates(uint8_t type, uint32_t at, uint32_t index, uint8_t passes) {
  for (size_t p = 0; p < std::size(kColourPasses); ++p) {
    if ((passes & kColourPasses[p]) == 0) continue;
    DrawState& state = draw_states_[p];
    switch (type) {
      case kVertexShader: state.vertex_shader = at; break;
      case kVertexBuffer: state.vertex_buffer = index; break;
      case kPixelShader: state.pixel_shader = at; break;
      case kShaderParams: state.shader_params = at; break;
      default: break;
    }
  }
}

// The hash of a vertex or pixel shader node's technique; none when it has no such technique or it could not be read.
std::optional<uint64_t> ModelConverter::TechniqueHash(uint32_t node, uint32_t technique, bool vertex) {
  const uint32_t count = vertex ? r_.U32(node + vs::kTechniqueCount) : r_.U16(node + ps::kTechniqueCount);
  const std::optional<uint32_t> table = r_.DataPointer(node + (vertex ? vs::kTechniques : ps::kTechniques));
  if (!table || technique >= count) return std::nullopt;
  const ShaderRecord& shader = Shader(*table + technique * (vertex ? vs::kTechniqueBytes : ps::kTechniqueBytes), vertex ? kVertexObjectBytes : kPixelObjectBytes);
  return shader.info ? std::optional<uint64_t>(shader.info->hash) : std::nullopt;
}

// A viewer's attribute of a vertex buffer: the stream 0 element of the input's usage, swizzled as the technique's
// shader fetches it (as the renderer repacks it, render/models/model_vertex.cpp), as two floats of a UV set or a
// normal's three normalised. Made once for each element, swizzle and kind; none when the buffer has no such element.
std::optional<uint32_t> ModelConverter::ViewerAccessor(const VertexBufferRecord& buffer, const xenos::ShaderInfo& shader, const MaterialVertexInput& input, ViewerAttribute kind) {
  const auto element = buffer.elements.find({input.usage, input.usage_index});
  if (element == buffer.elements.end()) return std::nullopt;
  uint16_t swizzle = 03210;
  for (const VertexFetch& f : shader.fetches) {
    if (f.Stream() == 0 && f.usage == input.usage && f.usage_index == input.usage_index) {
      swizzle = f.swizzle;
      break;
    }
  }
  const auto key = std::tuple{buffer.node, input.usage, input.usage_index, swizzle, kind};
  if (const auto found = viewer_accessors_.find(key); found != viewer_accessors_.end()) return found->second;

  const DecodedElement& decoded = element->second;
  const uint32_t components = kind == ViewerAttribute::kUv ? 2 : 3;
  std::vector<float> values(size_t(buffer.vertex_count) * components);
  for (uint32_t v = 0; v < buffer.vertex_count; ++v) {
    float raw[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    std::copy_n(decoded.values.begin() + size_t(v) * decoded.components, std::min(decoded.components, 4u), raw);
    float value[4];
    xenos::ApplySwizzle(raw, swizzle, value);
    if (kind == ViewerAttribute::kNormal) {
      const float length = std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
      const bool usable = std::isfinite(length) && length > 1e-6f;
      for (int c = 0; c < 3; ++c) value[c] = usable ? value[c] / length : (c == 2 ? 1.0f : 0.0f);
    }
    std::copy_n(value, components, values.begin() + size_t(v) * components);
  }
  const uint32_t accessor = glb_.Floats(values, components, kGltfArrayBuffer, false);
  viewer_accessors_.emplace(key, accessor);
  return accessor;
}

// The viewers' material of a geometry node's primitive (gltf_materials.h), from the draw state of the first colour pass
// it is drawn in; and the attributes it reads, the normal and its UV sets as TEXCOORD_n. A draw of no colour pass (the
// shadow's alone), or whose shaders the table lacks, keeps POSITION alone and no material.
void ModelConverter::ViewerMaterial(uint32_t flags, uint8_t passes, const VertexBufferRecord& buffer, nlohmann::json& primitive) {
  const auto pass = std::find_if(std::begin(kColourPasses), std::end(kColourPasses), [&](uint8_t bit) { return (passes & bit) != 0; });
  const DrawState* state = pass != std::end(kColourPasses) ? &draw_states_[size_t(pass - std::begin(kColourPasses))] : nullptr;
  const std::optional<ViewerShaders> shaders = state != nullptr && gltf_materials_ && state->vertex_buffer == buffer.node ? ViewerTechnique(*state) : std::nullopt;
  if (!shaders) {
    ++facts_.primitives_without_material;
    return;
  }
  const std::vector<SamplerLayer> layers = state->shader_params ? SamplerLayers(*state->shader_params) : std::vector<SamplerLayer>();
  const uint8_t alpha_to_coverage = state->shader_params ? r_.U8(*state->shader_params + sp::kAlphaToCoverage) : 0;
  const DrawMaterial material = gltf_materials_->For({shaders->pixel, layers, alpha_to_coverage, (*pass & kOpaquePass) == 0, (flags & kGeometryDoubleSided) != 0});
  if (!ViewerAttributes(buffer, *shaders, material, primitive["attributes"])) {
    ++facts_.primitives_without_material;
    return;
  }
  primitive["material"] = material.material;
}

// The technique a viewer's material is taken from: the first in the viewers' order whose shaders the table has and
// whose shown roles all have a UV set (ViewerRolesResolved); else the first whose shaders the table has.
std::optional<ViewerShaders> ModelConverter::ViewerTechnique(const DrawState& state) {
  if (!state.vertex_shader || !state.pixel_shader) return std::nullopt;
  std::optional<ViewerShaders> choice;
  for (const uint32_t technique : viewer_techniques_) {
    const std::optional<uint64_t> vertex_hash = TechniqueHash(*state.vertex_shader, technique, true);
    const std::optional<uint64_t> pixel_hash = TechniqueHash(*state.pixel_shader, technique, false);
    const VertexMaterial* vertex = vertex_hash ? materials_.Vertex(*vertex_hash) : nullptr;
    const PixelMaterial* pixel = pixel_hash ? materials_.Pixel(*pixel_hash) : nullptr;
    if (vertex == nullptr || pixel == nullptr) continue;
    const ShaderRecord& shader = Shader(*r_.DataPointer(*state.vertex_shader + vs::kTechniques) + technique * vs::kTechniqueBytes, kVertexObjectBytes);
    const bool resolved = ViewerRolesResolved(*pixel);
    if (!choice || resolved) choice = ViewerShaders{vertex, pixel, &*shader.info};
    if (resolved) break;
  }
  return choice;
}

// A shader params node's layers: by sampler, the texture slot it reads and its wrap flags.
std::vector<SamplerLayer> ModelConverter::SamplerLayers(uint32_t params) const {
  std::vector<SamplerLayer> layers;
  if (const std::optional<uint32_t> table = r_.DataPointer(params + sp::kLayers)) {
    for (uint32_t i = 0; i < r_.U8(params + sp::kLayerCount); ++i) layers.push_back({r_.U16(*table + i * sp::kLayerBytes), r_.U16(*table + i * sp::kLayerBytes + 2)});
  }
  return layers;
}

// The attributes a material reads, added to the primitive's: NORMAL where the shader reads a normal, and TEXCOORD_n for
// each UV set of the material, TEXCOORD_0 on. False, with none of the UV sets added, when the vertices lack one.
bool ModelConverter::ViewerAttributes(const VertexBufferRecord& buffer, const ViewerShaders& shaders, const DrawMaterial& material, nlohmann::json& attributes) {
  const auto input_of = [&](VertexRole role, uint8_t set) -> const MaterialVertexInput* {
    const auto found = std::find_if(shaders.vertex->inputs.begin(), shaders.vertex->inputs.end(), [&](const MaterialVertexInput& in) { return in.role == role && in.fetch_constant == kMaterialStream0 && (role != VertexRole::kUv || in.set == set); });
    return found == shaders.vertex->inputs.end() ? nullptr : &*found;
  };
  std::vector<uint32_t> uv_accessors;
  for (const uint8_t set : material.uv_sets) {
    const MaterialVertexInput* uv = input_of(VertexRole::kUv, set);
    const std::optional<uint32_t> accessor = uv ? ViewerAccessor(buffer, *shaders.vertex_shader, *uv, ViewerAttribute::kUv) : std::nullopt;
    if (!accessor) {
      Warn(std::format("geometry node {}: its material reads UV set {}, which its vertices do not hold", current_, set));
      return false;
    }
    uv_accessors.push_back(*accessor);
  }
  for (size_t n = 0; n < uv_accessors.size(); ++n) attributes[std::format("TEXCOORD_{}", n)] = uv_accessors[n];
  if (const MaterialVertexInput* normal = input_of(VertexRole::kNormal, 0)) {
    if (const std::optional<uint32_t> accessor = ViewerAccessor(buffer, *shaders.vertex_shader, *normal, ViewerAttribute::kNormal)) attributes["NORMAL"] = *accessor;
  }
  return true;
}

// A texture's PNG for the viewers' materials to embed: one of the model's own, made from its caff (all of them at the
// first ask), or a shared one from its own caff through the shared PNGs.
PngBytes ModelConverter::ViewerPng(const std::string& texture) {
  if (shared_pngs_ == nullptr) return nullptr;
  if (!private_pngs_) {
    private_pngs_.emplace();
    for (auto& [index, png] : CaffTexturePngs(caff_, owner_)) (*private_pngs_)[TextureName(owner_, index)] = std::move(png);
  }
  if (const auto found = private_pngs_->find(texture); found != private_pngs_->end()) return found->second;
  return texture.find('#') == std::string::npos ? shared_pngs_->Png(texture) : nullptr;
}

nlohmann::json ModelConverter::CullTree(uint32_t at, int depth) {
  const uint8_t type = r_.U8(at + vis::kType);
  std::vector<uint16_t> targets;
  if (const std::optional<uint32_t> list = r_.DataPointer(at + vis::kTargets)) {
    for (uint32_t i = 0; i < r_.U16(at + vis::kTargetCount); ++i) targets.push_back(r_.U16(*list + i * 2));
  }
  nlohmann::json node = {{"type", type}, {"targets", targets}};
  if (type == vis::kAabb) {
    node["min"] = Floats(at + vis::kBoundsMin, 3);
    node["max"] = Floats(at + vis::kBoundsMax, 3);
  }
  nlohmann::json children = nlohmann::json::array();
  std::unordered_set<uint32_t> seen;
  for (std::optional<uint32_t> child = r_.DataPointer(at + vis::kChild); child && depth < kMaxDepth && seen.insert(*child).second; child = r_.DataPointer(*child + vis::kSibling)) {
    children.push_back(CullTree(*child, depth + 1));
  }
  node["children"] = std::move(children);
  return node;
}

void ModelConverter::ModelTables(uint32_t s, nlohmann::json& ext) {
  // Textures: each slot's private texture by its index in the caff and the file the texture converter names it by
  // (after its slot), or its shared texture by name, aid and file.
  const std::vector<TextureSlot> slots = ReadSlots(caff_, r_, s);
  const std::map<uint32_t, TextureFileName> files = TextureFiles(caff_, owner_, slots);
  nlohmann::json textures = nlohmann::json::array();
  std::vector<MaterialSlot> material_slots;
  for (size_t i = 0; i < slots.size(); ++i) {
    const TextureSlot& slot = slots[i];
    nlohmann::json entry = nlohmann::json::object();
    std::string texture;  // the asset the slot holds
    if (slot.inner) {
      entry["inner"] = *slot.inner;
      if (const auto file = files.find(*slot.inner); file != files.end()) entry["file"] = file->second.file;
      texture = TextureName(owner_, *slot.inner);
    }
    if (!slot.shared.empty()) {
      entry["name"] = slot.shared;
      texture = slot.shared;
      if (const auto found = textures_(slot.shared)) {
        entry["aid"] = found->first;
        entry["file"] = found->second;
      } else {
        Warn(std::format("texture slot {} names {}, which no installed texture has", i, slot.shared));
      }
    }
    if (!texture.empty() && !slot.name.empty()) {
      std::vector<std::string>& names = facts_.texture_slots[texture];
      if (std::find(names.begin(), names.end(), slot.name) == names.end()) names.push_back(slot.name);
    }
    material_slots.push_back({slot.name, entry.contains("file") ? texture : std::string()});
    textures.push_back(std::move(entry));
  }
  facts_.textures = r_.U32(s + sg::kNumTextures);
  ext["textures"] = std::move(textures);
  ext["texture_slot_names"] = StringArray(s + sg::kTextureMapping, r_.U32(s + sg::kTextureMappingSize));
  const std::vector<std::string> techniques = StringArray(s + sg::kTechniques, r_.U32(s + sg::kTechniqueCount));
  ext["techniques"] = techniques;
  gltf_materials_.emplace(std::move(material_slots), glb_, [this](const std::string& texture) { return ViewerPng(texture); });
  viewer_techniques_ = ViewerTechniques(techniques);
  ext["colour_displacements"] = StringArray(s + sg::kColourDisplacementNames, r_.U32(s + sg::kColourDisplacementCount));

  // Blend shape units: the target names of each vertex buffer's streams.
  const std::optional<uint32_t> units = r_.DataPointer(s + sg::kBlendShapeList);
  for (uint32_t u = 0; units && u < r_.U32(s + sg::kBlendShapeListSize) && u < 256; ++u) {
    blend_units_.push_back(StringArray(*units + u * sg::kBlendUnitBytes + sg::kBlendUnitNames, r_.U32(*units + u * sg::kBlendUnitBytes + sg::kBlendUnitCount)));
  }
  ext["blend_shape_units"] = blend_units_;

  auto constants = [&](uint32_t list_slot, uint32_t count) {
    nlohmann::json out = nlohmann::json::array();
    const std::optional<uint32_t> list = r_.DataPointer(list_slot);
    for (uint32_t i = 0; list && i < count && i < 1024; ++i) {
      const uint32_t e = *list + i * sg::kConstBytes;
      const std::string name = r_.String(e);
      out.push_back({{"name", name.substr(0, std::min<size_t>(name.size(), sg::kConstNameBytes))}, {"count", r_.U32(e + sg::kConstCount)}, {"register", r_.U32(e + sg::kConstRegister)}});
    }
    return out;
  };
  ext["vertex_constants"] = constants(s + sg::kVsConstList, r_.U32(s + sg::kVsConstListSize));
  ext["vertex_constant_base"] = r_.I32(s + sg::kVsConstBase);
  ext["pixel_constants"] = constants(s + sg::kPsConstList, r_.U32(s + sg::kPsConstListSize));
  ext["pixel_constant_base"] = r_.I32(s + sg::kPsConstBase);

  nlohmann::json bits = nlohmann::json::array();
  const std::optional<uint32_t> bit_units = r_.DataPointer(s + sg::kBitUnits);
  for (uint32_t i = 0; bit_units && i < r_.U32(s + sg::kBitUnitCount) && i < 4096; ++i) {
    const uint32_t e = *bit_units + i * sg::kBitUnitBytes;
    std::vector<uint32_t> tail;
    for (uint32_t w = 0; w < sg::kBitTailWords; ++w) tail.push_back(r_.U32(e + sg::kBitTail + w * 4));
    bits.push_back({{"original_joint", r_.I32(e + sg::kBitOriginalJoint)}, {"mapped_joint", r_.I32(e + sg::kBitMappedJoint)}, {"position", Floats(e + sg::kBitPosition, 3)}, {"pivot", Floats(e + sg::kBitPivot, 3)}, {"box_min", Floats(e + sg::kBitBoxMin, 3)}, {"box_max", Floats(e + sg::kBitBoxMax, 3)}, {"identifier", r_.StringAt(e + sg::kBitIdentifier)}, {"tail", tail}});
  }
  ext["bits"] = std::move(bits);
  ext["num_joints"] = r_.I32(s + sg::kNumJoints);
  ext["num_extended_joints"] = r_.I32(s + sg::kNumExtendedJoints);
  ext["draw_node_count"] = r_.I32(s + sg::kVisArraySize);
  ext["vertex_buffer_list_size"] = r_.I32(s + sg::kVertexBufferListSize);
  ext["index_buffer_list_size"] = r_.I32(s + sg::kIndexBufferListSize);
  ext["vertex_declaration_list_size"] = r_.I32(s + sg::kVertexDeclarationListSize);
  ext["membranes"] = r_.I32(s + sg::kMembraneCount);
  ext["max_blend_shape_influences"] = r_.I32(s + sg::kMaxBlendShapeInfluences);
  ext["flags"] = r_.U32(s + sg::kFlags);
  ext["fur_physics_constraint"] = {r_.F32(s + sg::kFurConstraintOffset), r_.F32(s + sg::kFurConstraintRadius)};
  ext["membrane_units"] = MembraneUnits(s);
}

// The scene graph's membrane units (mb), for the native membranes (avatarModelMembraneConstruct): what the guest keeps,
// field for field. A vertex is a draw node's id and the vertex's index in that node, which the conversion keeps (node
// ids and vertex order are the console's).
nlohmann::json ModelConverter::MembraneUnits(uint32_t s) {
  nlohmann::json units = nlohmann::json::array();
  const std::optional<uint32_t> list = r_.DataPointer(s + sg::kMembranes);
  const uint32_t count = r_.U32(s + sg::kMembraneCount);
  if (!list || count == 0) {
    return units;
  }
  if (count > mb::kMaxUnits) {
    Warn(std::format("{} membrane units, more than the {} converted", count, mb::kMaxUnits));
  }
  const auto u16s = [this](uint32_t pointer_at, uint32_t count) {
    std::vector<uint16_t> out;
    const std::optional<uint32_t> at = r_.DataPointer(pointer_at);
    for (uint32_t i = 0; at && i < count && i < mb::kMaxList; ++i) out.push_back(r_.U16(*at + i * 2));
    return out;
  };
  for (uint32_t u = 0; u < count && u < mb::kMaxUnits; ++u) {
    const uint32_t unit = *list + u * mb::kUnitBytes;
    nlohmann::json joints = nlohmann::json::array();
    const std::optional<uint32_t> joint_list = r_.DataPointer(unit + mb::kJoints);
    const uint32_t joint_count = r_.U32(unit + mb::kJointCount);
    for (uint32_t j = 0; joint_list && j < joint_count && j < mb::kMaxJoints; ++j) {
      const uint32_t joint = *joint_list + j * mb::kJointBytes;
      std::vector<uint32_t> vertices;
      const std::optional<uint32_t> vertex_list = r_.DataPointer(joint + mb::kVertices);
      for (uint32_t v = 0; vertex_list && v < r_.U32(joint + mb::kVertexCount) && v < mb::kMaxList; ++v) {
        vertices.push_back(r_.U32(*vertex_list + v * mb::kVertexBytes));
        vertices.push_back(r_.U32(*vertex_list + v * mb::kVertexBytes + 4));
      }
      nlohmann::json weights = nlohmann::json::array();
      const std::optional<uint32_t> weight_list = r_.DataPointer(joint + mb::kWeights);
      for (uint32_t w = 0; weight_list && w < r_.U32(joint + mb::kWeightCount) && w < mb::kMaxList; ++w) {
        const uint32_t e = *weight_list + w * mb::kWeightBytes;
        weights.push_back({r_.U16(e), r_.F32(e + mb::kWeightValue)});
      }
      joints.push_back({{"vertices", vertices}, {"position", Floats(joint + mb::kPosition, 3)}, {"triangles", u16s(joint + mb::kJointTriangles, r_.U32(joint + mb::kJointTriangleCount))}, {"fixed", r_.U32(joint + mb::kFixed)}, {"weights", std::move(weights)}, {"stiffness", r_.F32(joint + mb::kJointStiffness)}, {"max_distance", r_.F32(joint + mb::kMaxDistance)}});
    }
    units.push_back({{"type", r_.I32(unit + mb::kType)}, {"stiffness", r_.F32(unit + mb::kStiffness)}, {"joints", std::move(joints)}, {"constraints", u16s(unit + mb::kConstraints, r_.U32(unit + mb::kConstraintCount) * 2)}, {"triangles", u16s(unit + mb::kTriangles, r_.U32(unit + mb::kTriangleCount) * 3)}});
  }
  return units;
}

// The unit table in the asset's order, each unit's contents read where its kind is known. A unit's bytes run to the
// next unit (by offset) or to the unit table, which follows the last one.
nlohmann::json ModelConverter::UnitList() {
  nlohmann::json list = nlohmann::json::array();
  const std::optional<uint32_t> units = r_.DataPointer(kModelUnits);
  if (!units) return list;
  struct Entry {
    uint32_t id = 0;
    std::optional<uint32_t> at;
  };
  std::vector<Entry> entries;
  for (uint32_t i = 0; i < r_.U32(kModelUnitCount) && i < kMaxUnits; ++i) entries.push_back({r_.U32(*units + i * kUnitBytes), r_.DataPointer(*units + i * kUnitBytes + 4)});
  std::vector<uint32_t> starts;
  for (const Entry& e : entries) {
    if (e.at) starts.push_back(*e.at);
  }
  starts.push_back(*units);
  std::sort(starts.begin(), starts.end());
  for (const Entry& e : entries) {
    nlohmann::json unit = {{"id", e.id}, {"converted", e.id == kUnitScenegraph}};
    if (e.id != kUnitScenegraph && e.at) {
      const auto next = std::upper_bound(starts.begin(), starts.end(), *e.at);
      const uint32_t end = next != starts.end() ? *next : uint32_t(r_.data().size());
      Unit(e.id, *e.at, end - *e.at, unit);
    }
    list.push_back(std::move(unit));
  }
  return list;
}

void ModelConverter::Unit(uint32_t id, uint32_t at, uint32_t bytes, nlohmann::json& unit) {
  switch (id) {
    case unit::kLocators: unit["locators"] = Locators(at); break;
    case unit::kVolumes: unit["volumes"] = Volumes(at, bytes); break;
    case unit::kExtent: unit["extent"] = Extent(at); break;
    case unit::kJointMap: unit["joint_map"] = JointMap(at, bytes); break;
    case unit::kSwitches: unit["switches"] = Switches(at, bytes); break;
    case unit::kLights: unit["lights"] = Lights(at); break;
    case unit::kVertexPath: unit["vertex_path"] = VertexPath(at); break;
    case unit::kGardenSetup: unit["garden_setup"] = GardenSetup(at); break;
    case unit::kAStar: unit["astar"] = AStar(at); break;
    case unit::kAStarBreak: unit["astar_break"] = AStarBreak(at); break;
    case unit::kMould: unit["mould"] = Mould(at); break;
    case unit::kTriHits: unit["triangle_hits"] = TriangleHits(at); break;
    default: return;  // not converted yet (docs/native_progress_assets.md, Models)
  }
  unit["converted"] = true;
}

nlohmann::json ModelConverter::Locators(uint32_t at) {
  nlohmann::json out = nlohmann::json::array();
  const uint32_t count = r_.U32(at);
  for (uint32_t i = 0; i < count && i < 65536; ++i) {
    const uint32_t e = at + 4 + i * unit::kLocatorBytes;
    out.push_back({{"id", r_.U16(e)}, {"joint", r_.I16(e + unit::kLocatorJoint)}, {"matrix", Floats(e + unit::kLocatorMatrix, 12)}});
  }
  return out;
}

// Volume records follow each other by their own size; the last has size 0 and its type's size.
nlohmann::json ModelConverter::Volumes(uint32_t at, uint32_t bytes) {
  nlohmann::json volumes = nlohmann::json::array();
  const uint32_t count = r_.U32(at);
  uint32_t e = at + unit::kVolumeFirst;
  for (uint32_t i = 0; i < count && i < 65536 && e < at + bytes; ++i) {
    const uint8_t type = r_.U8(e);
    const uint8_t size = r_.U8(e + unit::kVolumeSize);
    nlohmann::json v = {{"switch", r_.I16(e + unit::kVolumeSwitch)}, {"surface_mask", r_.U32(e + unit::kVolumeSurfaceMask)}, {"joint", r_.I16(e + unit::kVolumeJoint)}, {"surface_flags", r_.U16(e + unit::kVolumeSurfaceFlags)}, {"surface_type", r_.U8(e + unit::kVolumeSurfaceType)}, {"radius", r_.F32(e + unit::kVolumeRadius)}};
    uint32_t own = unit::kVolumeSphereBytes;
    if (type == unit::kVolumeSphere || type == unit::kVolumeSphereWithMaterial) {
      v["type"] = type == unit::kVolumeSphere ? "sphere" : "sphere_with_material";
      v["centre"] = Floats(e + unit::kVolumeCentre, 3);
      if (type == unit::kVolumeSphereWithMaterial) {
        v["material"] = r_.U32(e + unit::kVolumeMaterial);
        own = unit::kVolumeMaterialBytes;
      }
    } else if (type == unit::kVolumeCylinder) {
      v["type"] = "cylinder";
      v["height"] = r_.F32(e + unit::kVolumeHeight);
      v["base"] = Floats(e + unit::kVolumeBase, 3);
      v["axis"] = Floats(e + unit::kVolumeAxis, 3);
      own = unit::kVolumeCylinderBytes;
    } else {
      Warn(std::format("volume {} has type {}, which is not converted", i, type));
      v["type"] = type;
    }
    if (size != 0 && size != own) Warn(std::format("volume {} of type {} is {} bytes, not {}", i, type, size, own));
    if (size == 0 && i + 1 != count) Warn(std::format("volume {} of {} has size 0 before the last", i, count));
    volumes.push_back(std::move(v));
    e += size != 0 ? size : own;
  }
  return {{"cull_radius", r_.F32(at + unit::kVolumeCullRadius)}, {"volumes", std::move(volumes)}};
}

nlohmann::json ModelConverter::Extent(uint32_t at) {
  return {{"proximity_sphere_radius", r_.F32(at)}, {"bounding_sphere_centre", Floats(at + 4, 3)}, {"bounding_sphere_radius", r_.F32(at + 16)}, {"bounding_cylinder_offset", Floats(at + 20, 3)}, {"bounding_cylinder_height", r_.F32(at + 32)}, {"bounding_cylinder_radius", r_.F32(at + 36)}, {"bounding_box_min", Floats(at + 40, 3)}, {"bounding_box_max", Floats(at + 52, 3)}};
}

// The joint map is 77 bytes (76 in the older exports, which another unit or the unit table follows at once); the
// bytes after it to the next unit are padding.
nlohmann::json ModelConverter::JointMap(uint32_t at, uint32_t bytes) {
  if (bytes < unit::kJointMapOlderBytes) Warn(std::format("the joint map has {} bytes", bytes));
  std::vector<uint8_t> map;
  for (uint32_t i = 0; i < std::min(bytes, unit::kJointMapBytes); ++i) map.push_back(r_.U8(at + i));
  return map;
}

// The switches present, by index.
nlohmann::json ModelConverter::Switches(uint32_t at, uint32_t bytes) {
  const uint8_t count = r_.U8(at + unit::kSwitchCount);
  if (unit::kSwitchBits + (count + 7u) / 8u > bytes) Warn(std::format("the switch unit's {} switches run past its {} bytes", count, bytes));
  std::vector<uint32_t> present;
  for (uint32_t i = 0; i < count; ++i) {
    if ((r_.U8(at + unit::kSwitchBits + (i >> 3)) >> (i & 7u)) & 1u) present.push_back(i);
  }
  return {{"count", count}, {"unknown_01", r_.U8(at + unit::kSwitchUnknown)}, {"present", present}};
}

// A texture of a texture unit: a texture of the model's own caff by its asset index there (installed as
// "<model>#<index>"), or a shared texture by its name, with its aid and file.
nlohmann::json ModelConverter::TextureEntry(const std::optional<uint32_t>& inner, const std::string& shared, const std::string& file, const char* where, size_t index) {
  nlohmann::json entry = nlohmann::json::object();
  if (inner) {
    entry["inner"] = *inner;
    if (!file.empty()) entry["file"] = file;
  }
  if (!shared.empty()) {
    entry["name"] = shared;
    if (const auto found = textures_(shared)) {
      entry["aid"] = found->first;
      entry["file"] = found->second;
    } else {
      Warn(std::format("{} texture {} names {}, which no installed texture has", where, index, shared));
    }
  }
  return entry;
}

nlohmann::json ModelConverter::Lights(uint32_t at) {
  nlohmann::json lights = nlohmann::json::array();
  const std::optional<uint32_t> records = r_.DataPointer(at + unit::kLightRecords);
  for (uint32_t i = 0; records && i < r_.U32(at + unit::kLightCount) && i < 4096; ++i) {
    const uint32_t e = *records + i * unit::kLightBytes;
    nlohmann::json keys = nlohmann::json::array();
    if (const std::optional<uint32_t> list = r_.DataPointer(e + unit::kLightKeys)) keys = Floats(*list, r_.U32(e + unit::kLightKeyCount));
    lights.push_back({{"type", r_.I32(e + unit::kLightType)}, {"position", Floats(e + unit::kLightPosition, 3)}, {"radius", r_.F32(e + unit::kLightRadius)}, {"colour", Floats(e + unit::kLightColour, 4)}, {"joint", r_.I32(e + unit::kLightJoint)}, {"direction", Floats(e + unit::kLightDirection, 3)}, {"up", Floats(e + unit::kLightUp, 3)}, {"fov", r_.F32(e + unit::kLightFov)}, {"attenuation_distance", r_.F32(e + unit::kLightAttenuation)}, {"is_main", r_.U32(e + unit::kLightIsMain)}, {"colour_texture", r_.I32(e + unit::kLightColourTexture)}, {"noise_texture", r_.I32(e + unit::kLightNoiseTexture)}, {"keyframed_intensity", std::move(keys)}, {"animation_duration", r_.F32(e + unit::kLightDuration)}, {"animation_timestep", r_.F32(e + unit::kLightTimestep)}});
  }
  nlohmann::json textures = nlohmann::json::array();
  const std::optional<uint32_t> headers = r_.DataPointer(at + unit::kLightTextureHeaders);
  const std::optional<uint32_t> aids = r_.DataPointer(at + unit::kLightTextureAids);
  for (uint32_t i = 0; i < r_.U32(at + unit::kLightTextures) && i < kMaxTextureSlots; ++i) {
    std::optional<uint32_t> inner;
    if (headers) {
      if (const std::optional<AssetReader::Target> header = r_.Pointer(*headers + i * 4)) inner = caff_.sections[header->section - 1].asset;
    }
    textures.push_back(TextureEntry(inner, aids ? r_.StringAt(*aids + i * 4) : std::string(), {}, "light", i));
  }
  return {{"lights", std::move(lights)}, {"textures", std::move(textures)}};
}

// An enum value by its name; a value past the names is warned of and kept as its number.
nlohmann::json ModelConverter::VertexPathName(uint32_t value, std::span<const char* const> names, const char* what, uint32_t node) {
  if (value < names.size()) return names[value];
  Warn(std::format("vertex path node {}: {} {} has no name", node, what, value));
  return value;
}

// The index of the node a pointer slot points at (one of the path's nodes, from nodes), -1 for a null pointer. A pointer
// to anything else is warned of and given as -1.
int32_t ModelConverter::VertexPathNodeIndex(uint32_t slot, uint32_t nodes, uint32_t count, const char* what, uint32_t node) {
  const std::optional<uint32_t> target = r_.DataPointer(slot);
  if (!target) {
    if (r_.Pointer(slot)) Warn(std::format("vertex path node {}: its {} points outside the model", node, what));
    return -1;
  }
  const uint32_t offset = *target - nodes;
  if (*target < nodes || offset % vp::kNodeBytes != 0 || offset / vp::kNodeBytes >= count) {
    Warn(std::format("vertex path node {}: its {} points at no node", node, what));
    return -1;
  }
  return int32_t(offset / vp::kNodeBytes);
}

// A list of node indices (the entry, exit or event points), each checked against the node count.
nlohmann::json ModelConverter::VertexPathIndexList(uint32_t slot, uint32_t count, uint32_t nodes, const char* what) {
  std::vector<int32_t> indices;
  const std::optional<uint32_t> list = r_.DataPointer(slot);
  if (count != 0 && !list) Warn(std::format("the vertex path's {} {} have no list", count, what));
  for (uint32_t i = 0; list && i < count && i < vp::kMaxNodes; ++i) {
    const int32_t index = r_.I32(*list + i * 4);
    if (index < 0 || uint32_t(index) >= nodes) Warn(std::format("the vertex path's {} {} is node {} of {}", what, i, index, nodes));
    indices.push_back(index);
  }
  return indices;
}

// The vertex path: its nodes (their links as node indices), its paths and the entry, exit and event point lists.
nlohmann::json ModelConverter::VertexPath(uint32_t at) {
  const uint32_t count = std::min(r_.U32(at + vp::kNodeCount), vp::kMaxNodes);
  const std::optional<uint32_t> nodes = r_.DataPointer(at + vp::kNodes);
  if (count != 0 && !nodes) Warn(std::format("the vertex path's {} nodes have no list", count));
  nlohmann::json node_json = nlohmann::json::array();
  for (uint32_t i = 0; nodes && i < count; ++i) {
    const uint32_t e = *nodes + i * vp::kNodeBytes;
    std::vector<int32_t> connected;
    const uint32_t links = r_.U32(e + vp::kNodeConnectedCount);
    const std::optional<uint32_t> list = r_.DataPointer(e + vp::kNodeConnected);
    if (links != 0 && !list) Warn(std::format("vertex path node {}: its {} connected nodes have no list", i, links));
    for (uint32_t k = 0; list && k < links && k < vp::kMaxNodes; ++k) connected.push_back(VertexPathNodeIndex(*list + k * 4, *nodes, count, "connected node", i));
    node_json.push_back({{"type", VertexPathName(r_.U32(e + vp::kNodeType), vp::kNodeTypeNames, "type", i)}, {"path_type", VertexPathName(r_.U32(e + vp::kNodePathType), vp::kPathTypeNames, "path type", i)}, {"size", VertexPathName(r_.U32(e + vp::kNodeSize), vp::kSizeNames, "size", i)}, {"tier", r_.U16(e + vp::kNodeTier)}, {"path_id", r_.U16(e + vp::kNodePathId)}, {"event_id", r_.U16(e + vp::kNodeEventId)}, {"pos", Floats(e + vp::kNodePos, 3)}, {"normal", Floats(e + vp::kNodeNormal, 3)}, {"distance_to_dest", {r_.U16(e + vp::kNodeDistance), r_.U16(e + vp::kNodeDistance + 2)}}, {"connected", std::move(connected)}, {"tier_transition", VertexPathNodeIndex(e + vp::kNodeTierTransition, *nodes, count, "tier transition", i)}});
  }
  nlohmann::json paths = nlohmann::json::array();
  const std::optional<uint32_t> path_list = r_.DataPointer(at + vp::kPaths);
  for (uint32_t i = 0; path_list && i < r_.U32(at + vp::kPathCount) && i < vp::kMaxNodes; ++i) {
    const uint32_t e = *path_list + i * vp::kPathBytes;
    paths.push_back({{"maya_path_id", r_.I32(e + vp::kPathMayaId)}, {"path_type", VertexPathName(r_.U32(e + vp::kPathType), vp::kPathTypeNames, "path's type", i)}, {"path_size", VertexPathName(r_.U32(e + vp::kPathSize), vp::kSizeNames, "path's size", i)}, {"perch_points", r_.U16(e + vp::kPathPerchPoints)}, {"tier", r_.U16(e + vp::kPathTier)}, {"entry_points", r_.U16(e + vp::kPathEntryPoints)}, {"exit_points", r_.U16(e + vp::kPathExitPoints)}});
  }
  if (r_.U32(at + vp::kPathCount) != 0 && !path_list) Warn("the vertex path's paths have no list");
  return {{"version_id", r_.F32(at + vp::kVersion)}, {"nodes", std::move(node_json)}, {"paths", std::move(paths)}, {"entry_points", VertexPathIndexList(at + vp::kEntryPoints, r_.U32(at + vp::kEntryCount), count, "entry points")}, {"exit_points", VertexPathIndexList(at + vp::kExitPoints, r_.U32(at + vp::kExitCount), count, "exit points")}, {"event_points", VertexPathIndexList(at + vp::kEventPoints, r_.U32(at + vp::kEventCount), count, "event points")}};
}

// The garden setup: the ground's starting fields, an accessor of a number a vertex each, and the three lists of meshes.
// The A* grid: its sides and cell size, and its nodes as three accessors: the positions (VEC3 floats), the word at +12
// and the flags word at +14 (16 bit scalars). A grid whose nodes run past the data keeps none.
nlohmann::json ModelConverter::AStar(uint32_t at) {
  const uint32_t width = r_.U32(at + unit::kAStarWidth), height = r_.U32(at + unit::kAStarHeight);
  const uint64_t count = uint64_t(width) * height;
  const std::optional<uint32_t> nodes = r_.DataPointer(at + unit::kAStarNodes);
  if (count == 0 || count > unit::kMaxAStarNodes || !nodes || !r_.Has(*nodes, count * unit::kAStarNodeBytes)) {
    Warn(std::format("the A* grid's {} by {} nodes run past the data", width, height));
    return {{"width", 0}, {"height", 0}, {"cell", r_.I32(at + unit::kAStarCell)}};
  }
  std::vector<float> positions(static_cast<size_t>(count) * 3);
  std::vector<uint16_t> words(static_cast<size_t>(count));
  std::vector<uint16_t> flags(static_cast<size_t>(count));
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t e = *nodes + i * unit::kAStarNodeBytes;
    for (uint32_t c = 0; c < 3; ++c) positions[size_t(i) * 3 + c] = r_.F32(e + c * 4);
    words[i] = r_.U16(e + unit::kAStarNodeWord);
    flags[i] = r_.U16(e + unit::kAStarNodeFlags);
  }
  return {{"width", width}, {"height", height}, {"cell", r_.I32(at + unit::kAStarCell)}, {"positions", glb_.Floats(positions, 3, 0, false)}, {"words", glb_.Indices(words)}, {"flags", glb_.Indices(flags)}};
}

// The A* break connections: the node pairs as one accessor of 32 bit indices, two a pair.
nlohmann::json ModelConverter::AStarBreak(uint32_t at) {
  const uint32_t count = r_.U16(at + unit::kAStarBreakCount);
  const std::optional<uint32_t> pairs = r_.DataPointer(at + unit::kAStarBreakPairs);
  if (count == 0) {
    return {{"count", 0}};
  }
  if (count > unit::kMaxAStarBreakPairs || !pairs || !r_.Has(*pairs, uint64_t(count) * unit::kAStarBreakPairBytes)) {
    Warn(std::format("the A* break connections' {} pairs run past the data", count));
    return {{"count", 0}};
  }
  std::vector<uint32_t> nodes(size_t(count) * 2);
  for (uint32_t i = 0; i < nodes.size(); ++i) nodes[i] = r_.U32(*pairs + i * 4);
  return {{"count", count}, {"pairs", glb_.Indices(nodes)}};
}

// The mould: its vertices, its triangles with the layer each shapes, and its bounds. The pack holds the vertex count in
// the byte order of the machine that made it; the game goes by the triangles and never reads it.
nlohmann::json ModelConverter::Mould(uint32_t at) {
  const uint32_t vertex_count = std::byteswap(r_.U32(at + unit::kMouldVertexCount)), triangle_count = r_.U32(at + unit::kMouldTriangleCount);
  const std::optional<uint32_t> vertices = r_.DataPointer(at + unit::kMouldVertices), triangles = r_.DataPointer(at + unit::kMouldTriangles);
  nlohmann::json out = {{"min", Floats(at + unit::kMouldMin, 3)}, {"max", Floats(at + unit::kMouldMax, 3)}, {"vertex_count", 0}, {"triangle_count", 0}};
  const bool fits = vertices && triangles && vertex_count <= unit::kMaxMouldList && triangle_count <= unit::kMaxMouldList && r_.Has(*vertices, uint64_t(vertex_count) * unit::kMouldVertexBytes) && r_.Has(*triangles, uint64_t(triangle_count) * unit::kMouldTriangleBytes);
  if (!fits || vertex_count == 0 || triangle_count == 0) {
    Warn(std::format("the mould's {} vertices and {} triangles run past the data", vertex_count, triangle_count));
    return out;
  }
  std::vector<float> values(size_t(vertex_count) * 4);
  for (uint32_t i = 0; i < values.size(); ++i) values[i] = r_.F32(*vertices + i * 4);
  std::vector<uint32_t> corners;
  std::vector<uint32_t> layers;
  for (uint32_t i = 0; i < triangle_count; ++i) {
    const uint32_t e = *triangles + i * unit::kMouldTriangleBytes;
    for (uint32_t corner = 0; corner < 3; ++corner) corners.push_back(r_.U32(e + corner * 4));
    layers.push_back(r_.U32(e + 12));
  }
  if (std::any_of(corners.begin(), corners.end(), [vertex_count](uint32_t corner) { return corner >= vertex_count; })) {
    Warn("the mould's triangles name vertices it does not have");
    return out;
  }
  out["vertex_count"] = vertex_count;
  out["triangle_count"] = triangle_count;
  out["vertices"] = glb_.Floats(values, 4, 0, false);
  out["corners"] = glb_.Indices(corners);
  out["layers"] = glb_.Indices(layers);
  return out;
}

// The triangle hits: the positions the triangles share and the units, in order.
nlohmann::json ModelConverter::TriangleHits(uint32_t at) {
  const uint32_t position_count = r_.U32(at + unit::kTriHitPositionCount);
  const std::optional<uint32_t> positions = r_.DataPointer(at + unit::kTriHitPositions);
  if (position_count == 0 || position_count > unit::kMaxTriHitPositions || !positions || !r_.Has(*positions, uint64_t(position_count) * unit::kTriHitPositionBytes)) {
    Warn(std::format("the triangle hits' {} positions run past the data", position_count));
    return {{"position_count", 0}, {"units", nlohmann::json::array()}};
  }
  std::vector<float> values(size_t(position_count) * 3);
  for (uint32_t i = 0; i < values.size(); ++i) values[i] = r_.F32(*positions + i * 4);
  nlohmann::json units = nlohmann::json::array();
  const uint32_t count = r_.U32(at);
  if (count > unit::kMaxTriHitUnits) Warn(std::format("{} triangle hit units, more than the {} converted", count, unit::kMaxTriHitUnits));
  uint32_t e = at + unit::kTriHitFirst;
  for (uint32_t i = 0; i < count && i < unit::kMaxTriHitUnits; ++i) {
    const uint32_t size = r_.U32(e + unit::kTriHitUnitSize);
    if (!r_.Has(e, size) || size < unit::kTriHitFirst) {
      Warn(std::format("triangle hit unit {} has {} bytes, which run past the data", i, size));
      break;
    }
    const uint8_t type = r_.U8(e);
    if (type == unit::kTriHitCubesType || type == unit::kTriHitJointType) {
      nlohmann::json unit = type == unit::kTriHitCubesType ? TriangleHitCubes(e, position_count) : TriangleHitJoint(e, position_count);
      if (!unit.is_null()) units.push_back(std::move(unit));
    } else {
      Warn(std::format("triangle hit unit {} has type {}, which is not converted", i, type));
    }
    e += size;
  }
  return {{"position_count", position_count}, {"positions", glb_.Floats(values, 3, 0, false)}, {"units", std::move(units)}};
}

// The triangles of a list (its count, then its pointer) added to the unit's, in the original's order, which the hit
// tests go through. False when the list or what its triangles name runs past the data.
bool ModelConverter::AddHitTriangles(uint32_t entry, uint32_t positions, HitTriangles& triangles) {
  const uint32_t count = r_.U32(entry);
  const std::optional<uint32_t> list = count != 0 ? r_.DataPointer(entry + 4) : std::nullopt;
  if (count == 0) return true;
  if (!list || !r_.Has(*list, uint64_t(count) * unit::kTriHitPrimBytes)) return false;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t triangle = *list + i * unit::kTriHitPrimBytes;
    for (uint32_t corner = 0; corner < 3; ++corner) {
      triangles.corners.push_back(r_.U32(triangle + corner * 4));
      if (triangles.corners.back() >= positions) return false;
    }
    triangles.surface_masks.push_back(r_.U32(triangle + unit::kTriHitPrimSurfaceMask));
    triangles.groups.push_back(r_.U8(triangle + unit::kTriHitPrimGroup));
    triangles.surface_types.push_back(r_.U8(triangle + unit::kTriHitPrimSurfaceType));
  }
  return true;
}

void ModelConverter::PutHitTriangles(const HitTriangles& triangles, nlohmann::json& unit) {
  unit["triangle_count"] = triangles.surface_masks.size();
  if (triangles.surface_masks.empty()) return;
  unit["corners"] = glb_.Indices(triangles.corners);
  unit["surface_masks"] = glb_.Indices(triangles.surface_masks);
  unit["groups"] = glb_.Indices(triangles.groups);
  unit["surface_types"] = glb_.Indices(triangles.surface_types);
}

// A cubes unit: its grid, how many triangles each cell has, and the triangles cell by cell.
nlohmann::json ModelConverter::TriangleHitCubes(uint32_t at, uint32_t positions) {
  const auto ints = [this](uint32_t from) { return nlohmann::json{r_.I32(from), r_.I32(from + 4), r_.I32(from + 8)}; };
  nlohmann::json out = {{"type", "cubes"}, {"surface_mask", r_.U32(at + unit::kTriHitUnitSurfaceMask)}, {"low_cell", ints(at + unit::kCubesLow)}, {"high_cell", ints(at + unit::kCubesHigh)}, {"row", r_.I32(at + unit::kCubesRow)}, {"layer", r_.I32(at + unit::kCubesLayer)}, {"cell_size", r_.I32(at + unit::kCubesCellSize)}, {"origin", ints(at + unit::kCubesOrigin)}};
  const uint32_t cells = r_.U32(at + unit::kCubesCount);
  std::vector<uint32_t> per_cell;
  HitTriangles triangles;
  bool whole = cells != 0 && cells <= unit::kMaxTriHitCells && r_.Has(at + unit::kCubesCells, uint64_t(cells) * unit::kCubesCellBytes);
  for (uint32_t cell = 0; whole && cell < cells; ++cell) {
    const uint32_t entry = at + unit::kCubesCells + cell * unit::kCubesCellBytes;
    whole = AddHitTriangles(entry, positions, triangles);
    per_cell.push_back(r_.U32(entry));
  }
  if (!whole) {
    Warn(std::format("the triangle hits' {} cells or their triangles run past the data", cells));
    return nullptr;
  }
  out["cell_count"] = cells;
  out["triangles_per_cell"] = glb_.Indices(per_cell);
  PutHitTriangles(triangles, out);
  return out;
}

// A joint unit: its triangles, which move with one of the model's joints.
nlohmann::json ModelConverter::TriangleHitJoint(uint32_t at, uint32_t positions) {
  nlohmann::json out = {{"type", "joint"}, {"surface_mask", r_.U32(at + unit::kTriHitUnitSurfaceMask)}, {"joint", r_.U32(at + unit::kTriHitJoint)}};
  HitTriangles triangles;
  if (!AddHitTriangles(at + unit::kTriHitJointTriangles, positions, triangles)) {
    Warn("the triangles of a joint's triangle hits run past the data");
    return nullptr;
  }
  PutHitTriangles(triangles, out);
  return out;
}

nlohmann::json ModelConverter::GardenSetup(uint32_t at) {
  const uint32_t side = r_.U32(at + garden::kRowStride);
  const std::optional<uint32_t> vertices = r_.DataPointer(at + garden::kVertices);
  nlohmann::json fields = nlohmann::json::object();
  if (vertices && side <= garden::kMaxRowStride && r_.Has(*vertices, uint64_t(side) * side * garden::kVertexBytes) && side != 0) {
    std::vector<float> values(size_t(side) * side);
    for (uint32_t field = 0; field < garden::kFieldCount; ++field) {
      for (uint32_t v = 0; v < values.size(); ++v) values[v] = r_.F32(*vertices + v * garden::kVertexBytes + field * 4);
      fields[garden::kFieldNames[field]] = glb_.Floats(values, 1, 0, false);
    }
  } else {
    Warn(std::format("the garden setup's {} by {} vertices run past the data", side, side));
  }
  // The long grass meshes have 32 bit indices, the others 16 bit ones.
  return {{"row_stride", side}, {"fields", std::move(fields)}, {"perimeter", GardenMeshes(at + garden::kPerimeter, at + garden::kPerimeterCount, garden::kPerimeterMeshBytes, garden::kPerimeterElements, garden::kPerimeterStride, 2, "perimeter")}, {"long_grass", GardenMeshes(at + garden::kLongGrass, at + garden::kLongGrassCount, garden::kMeshBytes, garden::kLongGrassElements, garden::kLongGrassStride, 4, "long grass")}, {"water", GardenMeshes(at + garden::kWater, at + garden::kWaterCount, garden::kMeshBytes, garden::kWaterElements, garden::kWaterStride, 2, "water")}};
}

// A list of the garden setup's meshes: each with its box, an accessor per element of its vertices as the shader reads
// them, and its indices (triangles; the long grass quads over four copies of the vertices, index corner * count +
// vertex).
nlohmann::json ModelConverter::GardenMeshes(uint32_t list, uint32_t count_at, uint32_t record_bytes, std::span<const garden::Element> elements, uint32_t stride, uint32_t index_bytes, const char* what) {
  nlohmann::json out = nlohmann::json::array();
  const uint32_t count = r_.U32(count_at);
  const std::optional<uint32_t> records = r_.DataPointer(list);
  if (count != 0 && (!records || count > garden::kMaxMeshes)) Warn(std::format("the garden setup's {} meshes have no list of {}", what, count));
  for (uint32_t i = 0; records && i < count && i < garden::kMaxMeshes; ++i) {
    const uint32_t e = *records + i * record_bytes;
    const uint32_t vertex_count = r_.U32(e + garden::kMeshVertexCount), index_count = r_.U32(e + garden::kMeshIndexCount);
    const std::optional<AssetReader::Target> vertex_data = r_.Pointer(e + garden::kMeshVertices), index_data = r_.Pointer(e + garden::kMeshIndices);
    const std::span<const uint8_t> vertices = vertex_data ? Target(*vertex_data, uint64_t(vertex_count) * stride) : std::span<const uint8_t>();
    const std::span<const uint8_t> indices = index_data ? Target(*index_data, uint64_t(index_count) * index_bytes) : std::span<const uint8_t>();
    nlohmann::json mesh = {{"min", Floats(e + garden::kMeshMin, 3)}, {"max", Floats(e + garden::kMeshMax, 3)}, {"vertex_count", vertices.empty() ? 0 : vertex_count}, {"index_count", indices.empty() ? 0 : index_count}};
    if (record_bytes > garden::kMeshBytes) mesh["texture_set"] = r_.StringAt(e + garden::kMeshSetName);
    if (vertices.empty() || indices.empty()) {
      // Kept in the list without its data: the texture sets and patch textures go by a mesh's place.
      Warn(std::format("the garden setup's {} mesh {} has no vertices or indices", what, i));
      mesh["vertex_count"] = 0;
      mesh["index_count"] = 0;
      out.push_back(std::move(mesh));
      continue;
    }
    nlohmann::json attributes = nlohmann::json::object();
    for (const garden::Element& element : elements) {
      VertexFetch fetch;
      fetch.format = element.format;
      fetch.is_signed = element.is_signed;
      std::vector<float> values(size_t(vertex_count) * element.components);
      for (uint32_t v = 0; v < vertex_count; ++v) {
        float raw[4], value[4];
        xenos::DecodeRaw(fetch, vertices.data() + size_t(v) * stride + element.offset, raw);
        xenos::ApplySwizzle(raw, element.swizzle, value);
        std::copy_n(value, element.components, values.begin() + size_t(v) * element.components);
      }
      attributes[element.name] = glb_.Floats(values, element.components, kGltfArrayBuffer, element.offset == 0);
    }
    mesh["attributes"] = std::move(attributes);
    std::vector<uint32_t> list32(index_count);
    for (uint32_t k = 0; k < index_count; ++k) list32[k] = index_bytes == 4 ? LoadBigU32(indices.data() + size_t(k) * 4) : LoadBigU16(indices.data() + size_t(k) * 2);
    mesh["indices"] = glb_.Indices(std::span<const uint32_t>(list32));
    out.push_back(std::move(mesh));
  }
  return out;
}

ConvertedModel ModelConverter::Run() {
  ConvertedModel out;
  facts_.name = owner_.name;
  facts_.aid = owner_.aid;
  facts_.file = ModelFile(owner_);

  // The unit table: the scene graph is unit 0, the extension's own fields; the other units are listed by id, each with
  // its contents by name where the converter knows its kind.
  const std::optional<uint32_t> scenegraph = FindScenegraph(r_);
  nlohmann::json unit_list = UnitList();
  nlohmann::json ext = {{"version", kExtensionVersion}, {"asset", owner_.name}, {"aid", owner_.aid}, {"model_flags", r_.U32(kModelFlags)}, {"units", std::move(unit_list)}};
  nlohmann::json& json = glb_.json();
  if (!scenegraph) {
    // A model's extras are a model without a scene graph: their other units alone (the garden backgrounds' vertex
    // paths). A model or accessory needs one.
    if (owner_.type != kModelExtrasType) {
      out.facts = facts_;
      out.problem = "it has no scene graph unit";
      return out;
    }
    json["extensionsUsed"] = {kExtension};
    json["extensions"] = {{kExtension, std::move(ext)}};
    json.erase("accessors");
    json.erase("bufferViews");
    out.glb = glb_.Finish();
    out.facts = facts_;
    return out;
  }
  ModelTables(*scenegraph, ext);
  const std::optional<uint32_t> root = r_.DataPointer(*scenegraph + sg::kRoot);
  if (!root) {
    out.facts = facts_;
    out.problem = "its scene graph has no root node";
    return out;
  }
  visited_.insert(*root);
  Visit(*root, 0, kAllPasses);
  ext["nodes"] = nodes_;
  if (const std::optional<uint32_t> vis_root = r_.DataPointer(*scenegraph + sg::kVisRoot)) ext["cull_tree"] = CullTree(*vis_root, 0);
  facts_.shaders = uint32_t(hashes_.size());

  nlohmann::json scene_nodes = nlohmann::json::array();
  nlohmann::json gltf_nodes = nlohmann::json::array();
  for (size_t m = 0; m < meshes_.size(); ++m) {
    gltf_nodes.push_back({{"mesh", m}, {"name", meshes_[m]["name"]}});
    scene_nodes.push_back(m);
  }
  if (!meshes_.empty()) {
    json["meshes"] = meshes_;
    json["nodes"] = std::move(gltf_nodes);
    json["scenes"] = nlohmann::json::array({{{"name", owner_.name}, {"nodes", std::move(scene_nodes)}}});
    json["scene"] = 0;
  }
  json["extensionsUsed"] = {kExtension};
  json["extensions"] = {{kExtension, std::move(ext)}};
  if (gltf_materials_) {
    gltf_materials_->Write(json);
    facts_.materials = uint32_t(gltf_materials_->material_count());
  }
  if (json["accessors"].empty()) json.erase("accessors");
  if (json["bufferViews"].empty()) json.erase("bufferViews");
  out.glb = glb_.Finish();
  out.facts = facts_;
  return out;
}

}  // namespace

bool IsModelOwner(const TextureOwner& owner) { return owner.type == "model" || owner.type == "accessorymodel" || owner.type == kModelExtrasType; }

std::string ModelFile(const TextureOwner& owner) { return owner.type + "/" + owner.name + ".glb"; }

std::vector<TextureSlot> ReadModelTextureSlots(const Caff& caff, const TextureOwner& owner) {
  if (!IsModelOwner(owner) || caff.assets.empty() || caff.assets[0].data.empty()) return {};
  const AssetReader r(caff, 0);
  const std::optional<uint32_t> scenegraph = FindScenegraph(r);
  return scenegraph ? ReadSlots(caff, r, *scenegraph) : std::vector<TextureSlot>{};
}

ConvertedModel ConvertModel(const Caff& caff, const TextureOwner& owner, const TextureLookup& textures, SharedTexturePngs* shared_pngs) {
  if (caff.assets.empty() || caff.assets[0].data.empty()) return {{}, {}, "the caff has no model asset"};
  const ProgramMaterials& materials = ProgramMaterialTable();
  if (!materials.problem.empty()) return {{}, {}, materials.problem};
  return ModelConverter(caff, owner, textures, materials.table, shared_pngs).Run();
}

std::vector<std::string> ModelCsvColumns() { return {"name", "aid", "file", "draw_nodes", "geometry_nodes", "vertex_buffers", "vertices", "indices", "morph_targets", "techniques", "shaders", "textures", "warnings"}; }

std::vector<std::string> ModelCsvRow(const ModelFacts& f) {
  return {f.name, f.aid, f.file, std::to_string(f.draw_nodes), std::to_string(f.geometry_nodes), std::to_string(f.vertex_buffers), std::to_string(f.vertices), std::to_string(f.indices), std::to_string(f.morph_targets), std::to_string(f.techniques), std::to_string(f.shaders), std::to_string(f.textures), std::to_string(f.warnings)};
}

nlohmann::json ModelFactsToJson(const ModelFacts& f) {
  return {{"name", f.name}, {"aid", f.aid}, {"file", f.file}, {"draw_nodes", f.draw_nodes}, {"geometry_nodes", f.geometry_nodes}, {"vertex_buffers", f.vertex_buffers}, {"vertices", f.vertices}, {"indices", f.indices}, {"morph_targets", f.morph_targets}, {"techniques", f.techniques}, {"shaders", f.shaders}, {"textures", f.textures}, {"warnings", f.warnings}, {"warning_text", f.warning_text}, {"texture_slots", f.texture_slots}, {"materials", f.materials}, {"primitives_without_material", f.primitives_without_material}};
}

ModelFacts ModelFactsFromJson(const nlohmann::json& j) {
  ModelFacts f;
  f.name = j.value("name", "");
  f.aid = j.value("aid", "");
  f.file = j.value("file", "");
  f.draw_nodes = j.value("draw_nodes", 0u);
  f.geometry_nodes = j.value("geometry_nodes", 0u);
  f.vertex_buffers = j.value("vertex_buffers", 0u);
  f.vertices = j.value("vertices", uint64_t(0));
  f.indices = j.value("indices", uint64_t(0));
  f.morph_targets = j.value("morph_targets", 0u);
  f.techniques = j.value("techniques", 0u);
  f.shaders = j.value("shaders", 0u);
  f.textures = j.value("textures", 0u);
  f.warnings = j.value("warnings", 0u);
  f.warning_text = j.value("warning_text", std::vector<std::string>());
  f.texture_slots = j.value("texture_slots", std::map<std::string, std::vector<std::string>>());
  f.materials = j.value("materials", 0u);
  f.primitives_without_material = j.value("primitives_without_material", 0u);
  return f;
}

}  // namespace detip::install
