// The model loader: a model asset (a pinata, a prop, a garden's background), installed as model/<name>.glb by the
// installer's model converter (install/models.cpp, docs/native_install.md 2.3), given to the game as its native
// records: a db::dbModel_s (game/db/db_types.h) whose units are the scene graph (scenegraph::dbScenegraph_s and its
// draw and cull nodes, game/scenegraph/scenegraph_types.h) and the model's other units the converter installs (the
// locators, volumes, extent, joint map, switches, light volumes and vertex path). A model's extras (modelextras.cpp)
// load the same way: a model with no scene graph. The model's type init (meInitModel,
// game/db/db_model.cpp) then initialises its textures and its scene graph, and glModelMake, the avatar code and the
// scene graph code read the records by name.
//
// Everything comes from the glb's DETIP_scenegraph extension, found by name, and the accessors it names:
//
//   {"version": 3, "asset": ..., "model_flags": 8,
//    "units": [{"id": 0}, {"id": 2, "converted": true, "locators": [...]}, {"id": 6, "converted": false}, ...],
//    "nodes": [{"type": "vertex_buffer", "pass_mask": 3, "id": 4, "children": [5, 9], ...}, ...],
//    "cull_tree": {...}, "textures": [...], "texture_slot_names": [...], "techniques": [...], ...}
//
// * The draw nodes are in the game's walk order, each its type by name, its header (pass_mask, id, children by their
//   place in "nodes") and its type's fields (scenegraph_types.h names the field each member comes from). A vertex
//   buffer's elements are float accessors of the vertex count, interleaved into the node's CPU vertices; its blend
//   shape targets VEC3 accessors; a geometry node's index lists 16 bit index accessors. The renderer makes its GPU
//   buffers from these (docs/native_renderer.md 3.3); nothing is drawn yet.
// * The texture unit: a texture of the model's own caff ("inner") is the texture asset "<model>#<inner>" of the index,
//   loaded through the texture loader (its dbTexture_s and renderer texture) and released with the model; a shared
//   one ("name") is opened by meInitModel through the asset manager, as on the console.
// * The vertex path (unit 21, "vertex_path"): its nodes with their links as node indices, which become pointers into
//   the record's own node list, its paths and its entry, exit and event point lists (db::dbVertexPath_s).
// * The garden setup (unit 10, "garden_setup"): the ground's starting fields, a float accessor each, and its perimeter,
//   long grass and water meshes, an accessor per vertex element, interleaved into db_types.h's vertex structs.
// * The A* grid (unit 9, "astar") and the A* break connections (unit 14, "astar_break"): the grid's nodes, and the node
//   pairs whose connection the background breaks (db::dbAStar_s, db::dbAStarBreakConnection_s).
// * The triangle hits (unit 6, "triangle_hits"): the positions, and a grid of cells of triangles for each unit
//   or the triangles of a joint (db::dbTriHit_s), the collision of a background outside the plot.
// * The mould (unit 19, "mould"): the shape a home, a fence or a path presses into the ground (db::dbMoldGeometry_s).
// * A unit the converter lists without converting it is not given, and meGetUnit finds none: the triangle hits and the
//   mould of an install older than converter version 12.
//
// A glb of another extension version is refused (the install predates this loader's converter version: install
// again); so is one lacking a field the records need, naming every one it lacks with its place, and one with a value
// its field cannot hold, naming it. Every record lives in blocks of the native allocator, so a Ptr can point at it in
// 32 bit pointer mode, freed with the model.

#include "assets/loaders/model_loader.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
#include <type_traits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "core/byte_text.h"
#include "core/native_alloc.h"
#include "game/db/db_types.h"
#include "game/scenegraph/scenegraph_types.h"

namespace detip::native::assets {

extern const Loader kLoaderTexture;  // texture.cpp: the model's own textures load through it

namespace {

namespace sg = scenegraph;
using nlohmann::json;

constexpr const char* kExtension = "DETIP_scenegraph";

// The glb container: its header, then the json chunk and the binary chunk.
constexpr uint32_t kGlbMagic = 0x46546C67;  // "glTF"
constexpr uint32_t kGlbVersion = 2;
constexpr uint32_t kChunkJson = 0x4E4F534A;
constexpr uint32_t kChunkBinary = 0x004E4942;
constexpr uint32_t kGlbHeaderBytes = 12;
constexpr uint32_t kChunkHeaderBytes = 8;

// glTF accessor component types.
constexpr uint32_t kComponentFloat = 5126;
constexpr uint32_t kComponentUnsignedShort = 5123;
constexpr uint32_t kComponentUnsignedInt = 5125;

// The draw node types by the extension's names, in kNode... order.
constexpr std::string_view kNodeTypeNames[] = {"group", "vertex_shader", "vertex_buffer", "pixel_shader", "shader_params", "rigid_index", "geometry", "fur_geometry"};
static_assert(std::size(kNodeTypeNames) == sg::kNodeTypeCount);

// The usages by the names the converter writes (D3DDECLUSAGE order); "ATTR" is a fetch no declared element names.
constexpr std::string_view kUsageNames[] = {"POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD", "TANGENT", "BINORMAL", "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH", "SAMPLE"};
static_assert(std::size(kUsageNames) == sg::kUsageCount);
constexpr std::string_view kUsageUnpairedName = "ATTR";

uint32_t LoadU32(const uint8_t* bytes) {
  uint32_t value;
  std::memcpy(&value, bytes, sizeof(value));
  return value;
}

// What a model's records live in, freed with it: the native allocator's blocks and the model's own textures.
struct ModelBlocks {
  std::vector<void*> blocks;
  std::vector<Loaded> textures;
  uint64_t bytes = 0;
};

// The asset's data: the model record first, so the pointer the game gets is the owner's.
struct ModelOwner {
  db::dbModel_s model;
  ModelBlocks* blocks;
};

void Release(void* data) {
  ModelOwner* owner = static_cast<ModelOwner*>(data);
  for (void* block : owner->blocks->blocks) {
    Free(block);
  }
  for (const Loaded& texture : owner->blocks->textures) {
    if (texture.release != nullptr) {
      texture.release(texture.data);
    } else {
      Free(texture.data);
    }
  }
  delete owner->blocks;
  Free(owner);
}

// The glb's chunks.
struct Glb {
  json document;
  std::span<const uint8_t> binary;
};

bool ParseGlb(std::span<const uint8_t> bytes, Glb& glb, std::string* problem) {
  if (bytes.size() < kGlbHeaderBytes + kChunkHeaderBytes || LoadU32(bytes.data()) != kGlbMagic || LoadU32(bytes.data() + 4) != kGlbVersion) {
    *problem = "not a glb (glTF 2.0 binary)";
    return false;
  }
  size_t at = kGlbHeaderBytes;
  bool haveJson = false;
  while (at + kChunkHeaderBytes <= bytes.size()) {
    const uint32_t length = LoadU32(bytes.data() + at);
    const uint32_t type = LoadU32(bytes.data() + at + 4);
    at += kChunkHeaderBytes;
    if (length > bytes.size() - at) {
      *problem = "a glb chunk runs past the end of the file";
      return false;
    }
    const std::span<const uint8_t> chunk = bytes.subspan(at, length);
    if (type == kChunkJson) {
      glb.document = json::parse(TextOf(chunk), nullptr, false);
      if (glb.document.is_discarded()) {
        *problem = "the glb's json chunk is not json";
        return false;
      }
      haveJson = true;
    } else if (type == kChunkBinary) {
      glb.binary = chunk;
    }
    at += length;
  }
  if (!haveJson) {
    *problem = "the glb has no json chunk";
    return false;
  }
  return true;
}

// Reads the extension's objects by field name, noting every name an object lacks (with its place) and the first value
// that does not fit its field.
class Fields {
 public:
  void Begin(const json& object, std::string where) {
    object_ = &object;
    where_ = std::move(where);
  }

  const std::string& Where() const { return where_; }

  // The value of a field, null (and noted) when the object lacks it.
  const json* Need(std::string_view name) {
    if (!object_->is_object()) {
      Bad(name, "not an object");
      return nullptr;
    }
    const auto found = object_->find(std::string(name));
    if (found == object_->end()) {
      missing_.push_back(std::format("{} \"{}\"", where_, name));
      return nullptr;
    }
    return &*found;
  }

  // The value of a field the object may lack.
  const json* Optional(std::string_view name) const {
    if (!object_->is_object()) {
      return nullptr;
    }
    const auto found = object_->find(std::string(name));
    return found != object_->end() && !found->is_null() ? &*found : nullptr;
  }

  template <typename T>
  void Read(std::string_view name, T& out) {
    if (const json* value = Need(name)) {
      Value(*value, name, out);
    }
  }

  // A run of N numbers.
  template <typename T, size_t N>
  void Read(std::string_view name, T (&out)[N]) {
    if (const json* value = Need(name)) {
      Values(*value, name, out, N);
    }
  }

  // Text, empty (and noted) when missing or not text.
  std::string Text(std::string_view name) {
    const json* value = Need(name);
    if (value == nullptr) {
      return {};
    }
    if (!value->is_string()) {
      Bad(name, "not text");
      return {};
    }
    return value->get<std::string>();
  }

  // A true or false as 1 or 0.
  uint8_t Flag(std::string_view name) {
    const json* value = Need(name);
    if (value == nullptr) {
      return 0;
    }
    if (!value->is_boolean()) {
      Bad(name, "not true or false");
      return 0;
    }
    return value->get<bool>() ? 1 : 0;
  }

  void Read(std::string_view name, ml::mlVec& out) {
    float values[3] = {};
    Read(name, values);
    out = {values[0], values[1], values[2]};
  }

  // An array (empty, and noted, when the field is missing or not an array).
  const json& Array(std::string_view name) {
    static const json kEmpty = json::array();
    const json* value = Need(name);
    if (value == nullptr) {
      return kEmpty;
    }
    if (!value->is_array()) {
      Bad(name, "not an array");
      return kEmpty;
    }
    return *value;
  }

  // A whole number in [low, high].
  template <typename T>
  void Value(const json& value, std::string_view name, T& out) {
    if constexpr (std::is_same_v<T, float>) {
      if (!value.is_number()) {
        Bad(name, "not a number");
        return;
      }
      out = value.get<float>();
    } else {
      static_assert(std::is_integral_v<T>);
      if (!value.is_number_integer()) {
        Bad(name, "not a whole number");
        return;
      }
      const int64_t number = value.get<int64_t>();
      if (number < static_cast<int64_t>(std::numeric_limits<T>::min()) || number > static_cast<int64_t>(std::numeric_limits<T>::max())) {
        Bad(name, std::format("{} does not fit", number));
        return;
      }
      out = static_cast<T>(number);
    }
  }

  // An array of count numbers.
  template <typename T>
  void Values(const json& value, std::string_view name, T* out, size_t count) {
    if (!value.is_array() || value.size() != count) {
      Bad(name, std::format("not {} numbers", count));
      return;
    }
    for (size_t i = 0; i < count; ++i) {
      Value(value[i], name, out[i]);
    }
  }

  void Bad(std::string_view name, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("{} \"{}\": {}", where_, name, why);
    }
  }

  // False with the problem when anything was missing or did not fit.
  bool Clean(std::string* problem) const {
    if (!missing_.empty()) {
      std::string list;
      for (const std::string& name : missing_) {
        list += (list.empty() ? "" : ", ") + name;
      }
      *problem = std::format("the glb's {} lacks {}", kExtension, list);
      return false;
    }
    if (!error_.empty()) {
      *problem = error_;
      return false;
    }
    return true;
  }

  bool Failed() const { return !missing_.empty() || !error_.empty(); }

 private:
  const json* object_ = nullptr;
  std::string where_;
  std::vector<std::string> missing_;
  std::string error_;
};

// Builds one model's records.
class ModelBuilder {
 public:
  ModelBuilder(const Glb& glb, const LoadRequest& request, ModelBlocks& blocks) : glb_(glb), request_(request), blocks_(blocks) {}

  bool Build(db::dbModel_s& model, std::string* problem);

 private:
  // A cleared block of count Ts (one at least) from the native allocator, owned by the model.
  template <typename T>
  T* Make(size_t count = 1) {
    const size_t bytes = sizeof(T) * std::max<size_t>(count, 1);
    void* block = AllocateCleared(bytes, kAlignmentOf<T>);
    if (block == nullptr) {
      outOfMemory_ = true;
      return nullptr;
    }
    blocks_.blocks.push_back(block);
    blocks_.bytes += bytes;
    return static_cast<T*>(block);
  }
  char* MakeString(std::string_view text);
  Ptr<Ptr<char>> MakeStrings(const json& names, std::string_view field, int32_t* count);

  // The accessors the extension names.
  bool AccessorBytes(uint32_t accessor, uint32_t component, uint32_t components, std::span<const uint8_t>* bytes, uint32_t* count);
  float* FloatAccessor(const json& value, std::string_view field, uint32_t components, uint32_t expectedCount);
  uint16_t* IndexAccessor(const json& value, std::string_view field, uint32_t* count);
  uint32_t* LongIndexAccessor(const json& value, std::string_view field, uint32_t expectedCount);

  sg::dbScenegraph_s* Scenegraph(const json& ext);
  sg::ndGroup_s* Node(const json& node, uint32_t index);
  void VertexShader(sg::ndVertexShader_s& node);
  void VertexBuffer(sg::ndVertexBuffer_s& node);
  void PixelShader(sg::ndPixelShader_s& node);
  void ShaderParams(sg::ndShaderParams_s& node);
  void RigidIndex(sg::ndRigidIndex_s& node);
  void Geometry(sg::ndGeometry_s& node);
  void FurGeometry(sg::ndFurGeometry_s& node);
  void ShaderConstants(const json& ext, std::string_view field, Ptr<sg::dbCustomShaderConst_s>& list, int32_t& count);
  void Bits(const json& ext, sg::dbScenegraph_s& scenegraph);
  void Membranes(const json& ext, sg::dbScenegraph_s& scenegraph);
  sg::ndVisGroup_s* CullNode(const json& node, sg::ndVisGroup_s* parent, uint32_t depth);
  void TextureUnit(const json& textures, std::string_view where, sg::dbModelTextureUnit_s& unit);

  void* Unit(int32_t id, const json& unit);
  db::dbLocator_s* Locators(const json& locators);
  db::dbModelVolumeList_s* Volumes(const json& volumes);
  db::dbExtent_s* Extent(const json& extent);
  db::dbJointMap_s* JointMap(const json& map);
  db::dbModelSwitches_s* Switches(const json& switches);
  db::dbLightVolumes_s* Lights(const json& lights);
  db::dbVertexPath_s* VertexPath(const json& path);
  db::dbGardenSetup_s* GardenSetup(const json& setup);
  db::dbAStar_s* AStar(const json& grid);
  db::dbAStarBreakConnection_s* AStarBreak(const json& object);
  db::dbMoldGeometry_s* Mould(const json& object);
  db::dbTriHit_s* TriangleHits(const json& object);
  bool HitTriangles(uint32_t positions, uint32_t& count, db::dbTriHitPrim_s*& triangles);
  bool HitCubes(uint32_t positions, uint32_t cells, db::dbTriHitBanjoCubes_s& out);
  bool HitJoint(uint32_t positions, db::dbTriHitJoint_s& out);
  // An element of a garden mesh's vertex: its accessor's name and where its floats go in the vertex struct.
  struct MeshElement {
    std::string_view name;
    size_t offset;
    uint32_t components;
  };
  db::dbGardenMesh_s* GardenMeshes(const json& meshes, std::string_view list, std::span<const MeshElement> elements, size_t vertexFloats, bool textureSets, int32_t& count);
  template <typename E, size_t N>
  E EnumByName(std::string_view field, const char* const (&names)[N]);
  Ptr<int32_t> NodeIndexList(std::string_view field, int32_t nodes, int32_t& count);

  const Glb& glb_;
  const LoadRequest& request_;
  ModelBlocks& blocks_;
  Fields fields_;
  const json* nodeObject_ = nullptr;  // the draw node being read
  bool outOfMemory_ = false;
  std::string textureProblem_;
};

char* ModelBuilder::MakeString(std::string_view text) {
  char* out = Make<char>(text.size() + 1);
  if (out != nullptr) {
    std::memcpy(out, text.data(), text.size());
  }
  return out;
}

// An array of names as text, null for an empty array.
Ptr<Ptr<char>> ModelBuilder::MakeStrings(const json& names, std::string_view field, int32_t* count) {
  *count = 0;
  if (!names.is_array()) {
    fields_.Bad(field, "not an array");
    return nullptr;
  }
  if (names.empty()) {
    return nullptr;
  }
  Ptr<char>* out = Make<Ptr<char>>(names.size());
  if (out == nullptr) {
    return nullptr;
  }
  for (size_t i = 0; i < names.size(); ++i) {
    if (!names[i].is_string()) {
      fields_.Bad(field, "holds a name that is not text");
      continue;
    }
    out[i] = MakeString(names[i].get_ref<const std::string&>());
  }
  *count = static_cast<int32_t>(names.size());
  return out;
}

bool ModelBuilder::AccessorBytes(uint32_t accessor, uint32_t component, uint32_t components, std::span<const uint8_t>* bytes, uint32_t* count) {
  static constexpr std::string_view kTypes[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
  // The arrays themselves: json::value() would copy them for every accessor read.
  static const json kEmpty = json::array();
  const auto accessorList = glb_.document.find("accessors");
  const auto viewList = glb_.document.find("bufferViews");
  const json& accessors = accessorList != glb_.document.end() ? *accessorList : kEmpty;
  const json& views = viewList != glb_.document.end() ? *viewList : kEmpty;
  if (accessor >= accessors.size()) {
    return false;
  }
  const json& a = accessors[accessor];
  if (a.value("componentType", 0u) != component || a.value("type", std::string()) != kTypes[components] || !a.contains("bufferView")) {
    return false;
  }
  const uint32_t view = a.value("bufferView", 0u);
  if (view >= views.size()) {
    return false;
  }
  const json& v = views[view];
  const uint64_t start = uint64_t(v.value("byteOffset", 0u)) + a.value("byteOffset", 0u);
  const uint64_t elementBytes = uint64_t(component == kComponentUnsignedShort ? 2 : 4) * components;
  *count = a.value("count", 0u);
  const uint64_t size = elementBytes * *count;
  if (start + size > glb_.binary.size() || a.value("byteOffset", 0u) + size > v.value("byteLength", uint64_t(0))) {
    return false;
  }
  *bytes = glb_.binary.subspan(start, size);
  return true;
}

// A float accessor of `components` floats an element, copied into a block; expectedCount elements unless it is 0.
float* ModelBuilder::FloatAccessor(const json& value, std::string_view field, uint32_t components, uint32_t expectedCount) {
  std::span<const uint8_t> bytes;
  uint32_t count = 0;
  if (!value.is_number_unsigned() || !AccessorBytes(value.get<uint32_t>(), kComponentFloat, components, &bytes, &count)) {
    fields_.Bad(field, std::format("not an accessor of {} float{} an element", components, components == 1 ? "" : "s"));
    return nullptr;
  }
  if (expectedCount != 0 && count != expectedCount) {
    fields_.Bad(field, std::format("an accessor of {} elements, not {}", count, expectedCount));
    return nullptr;
  }
  float* out = Make<float>(size_t(count) * components);
  if (out != nullptr && !bytes.empty()) {
    std::memcpy(out, bytes.data(), bytes.size());
  }
  return out;
}

uint16_t* ModelBuilder::IndexAccessor(const json& value, std::string_view field, uint32_t* count) {
  std::span<const uint8_t> bytes;
  if (!value.is_number_unsigned() || !AccessorBytes(value.get<uint32_t>(), kComponentUnsignedShort, 1, &bytes, count)) {
    fields_.Bad(field, "not an accessor of 16 bit indices");
    return nullptr;
  }
  uint16_t* out = Make<uint16_t>(*count);
  if (out != nullptr && !bytes.empty()) {
    std::memcpy(out, bytes.data(), bytes.size());
  }
  return out;
}

uint32_t* ModelBuilder::LongIndexAccessor(const json& value, std::string_view field, uint32_t expectedCount) {
  std::span<const uint8_t> bytes;
  uint32_t count = 0;
  if (!value.is_number_unsigned() || !AccessorBytes(value.get<uint32_t>(), kComponentUnsignedInt, 1, &bytes, &count) || count != expectedCount) {
    fields_.Bad(field, std::format("not an accessor of {} 32 bit indices", expectedCount));
    return nullptr;
  }
  uint32_t* out = Make<uint32_t>(count);
  if (out != nullptr && !bytes.empty()) {
    std::memcpy(out, bytes.data(), bytes.size());
  }
  return out;
}

// A usage by its name ("TEXCOORD"), or the usage and index of an element's attribute name ("POSITION", "_TEXCOORD1",
// "_NORMAL0_AT6"); false for a name that is neither.
bool UsageOf(std::string_view name, uint8_t* usage) {
  if (name == kUsageUnpairedName) {
    *usage = sg::kUsageUnpaired;
    return true;
  }
  for (uint8_t u = 0; u < sg::kUsageCount; ++u) {
    if (name == kUsageNames[u]) {
      *usage = u;
      return true;
    }
  }
  return false;
}

bool AttributeUsage(std::string_view attribute, uint8_t* usage, uint8_t* index) {
  if (attribute == "POSITION") {
    *usage = sg::kUsagePosition;
    *index = 0;
    return true;
  }
  if (attribute.empty() || attribute[0] != '_') {
    return false;
  }
  attribute.remove_prefix(1);
  attribute = attribute.substr(0, attribute.find("_AT"));
  const size_t digits = attribute.find_first_of("0123456789");
  if (digits == std::string_view::npos || !UsageOf(attribute.substr(0, digits), usage)) {
    return false;
  }
  const std::string_view number = attribute.substr(digits);
  return std::from_chars(number.data(), number.data() + number.size(), *index).ptr == number.data() + number.size();
}

// A swizzle or shader hash written as digits of a base ("0210" octal, "00A1..." hex).
template <typename T>
bool ParseDigits(const json& value, int base, T* out) {
  if (!value.is_string()) {
    return false;
  }
  const std::string& text = value.get_ref<const std::string&>();
  const auto result = std::from_chars(text.data(), text.data() + text.size(), *out, base);
  return !text.empty() && result.ec == std::errc() && result.ptr == text.data() + text.size();
}

void ModelBuilder::VertexShader(sg::ndVertexShader_s& node) {
  fields_.Read("texcoord_sets", node.numTexcoordSets);
  fields_.Read("skinning_influences", node.numSkinningInfluences);
  fields_.Read("blend_shapes", node.numBlendShapes);
  fields_.Read("flags", node.flags);
  const json& techniques = fields_.Array("techniques");
  node.numTechniques = static_cast<uint32_t>(techniques.size());
  node.techniques = Make<sg::ndVertexShaderTechnique_s>(techniques.size());
  for (size_t t = 0; t < techniques.size() && node.techniques != nullptr; ++t) {
    const json& technique = techniques[t];
    if (technique.is_null()) {
      continue;  // the node has no shader for the technique
    }
    sg::ndVertexShaderTechnique_s& out = node.techniques[t];
    const std::string where = fields_.Where();
    fields_.Begin(technique, std::format("{} technique {}", where, t));
    if (const json* hash = fields_.Need("hash"); hash != nullptr && !ParseDigits(*hash, 16, &out.hash)) {
      fields_.Bad("hash", "not 16 hex digits");
    }
    out.declarationOrder = fields_.Text("pairing") == "declaration_order" ? 1 : 0;
    const json& inputs = fields_.Array("inputs");
    out.numFetches = static_cast<uint32_t>(inputs.size());
    out.fetches = Make<sg::ndVertexFetch_s>(inputs.size());
    for (size_t i = 0; i < inputs.size() && out.fetches != nullptr; ++i) {
      sg::ndVertexFetch_s& fetch = out.fetches[i];
      fields_.Begin(inputs[i], std::format("{} technique {} input {}", where, t, i));
      if (!UsageOf(fields_.Text("usage"), &fetch.usage)) {
        fields_.Bad("usage", "not a usage name");
      }
      fields_.Read("usage_index", fetch.usageIndex);
      fields_.Read("stream", fetch.stream);
      fields_.Read("offset_dwords", fetch.offsetDwords);
      fields_.Read("stride_dwords", fetch.strideDwords);
      fields_.Read("format", fetch.format);
      fetch.isSigned = fields_.Flag("signed");
      fetch.isInteger = fields_.Flag("integer");
      fields_.Read("exp_adjust", fetch.expAdjust);
      if (const json* swizzle = fields_.Need("swizzle"); swizzle != nullptr && !ParseDigits(*swizzle, 8, &fetch.swizzle)) {
        fields_.Bad("swizzle", "not octal digits");
      }
      if (const json* others = fields_.Optional("other_swizzles"); others != nullptr && others->is_array() && !others->empty()) {
        fetch.numOtherSwizzles = static_cast<uint8_t>(std::min<size_t>(others->size(), UINT8_MAX));
        fetch.otherSwizzles = Make<uint16_t>(others->size());
        for (size_t k = 0; k < fetch.numOtherSwizzles && fetch.otherSwizzles != nullptr; ++k) {
          if (!ParseDigits((*others)[k], 8, &fetch.otherSwizzles[k])) {
            fields_.Bad("other_swizzles", "not octal digits");
          }
        }
      }
    }
    fields_.Begin(*nodeObject_, where);
  }
}

void ModelBuilder::VertexBuffer(sg::ndVertexBuffer_s& node) {
  fields_.Read("dynamic", node.isDynamic);
  uint32_t vertexCount = 0;
  fields_.Read("vertex_count", vertexCount);
  node.numVerticesPerStream = static_cast<int32_t>(std::min<uint32_t>(vertexCount, INT32_MAX));
  fields_.Read("blend_unit", node.blendShapeIndex);
  fields_.Read("blend_influences", node.numBlendShapeInfluences);
  fields_.Read("blend_scale", node.blendShapeScale);
  const json& streams = fields_.Array("streams");
  node.numStreamLists = static_cast<uint8_t>(std::min<size_t>(streams.size(), UINT8_MAX));
  node.streamLists = Make<sg::ndVertexBufferStream_s>(streams.size());
  const std::string where = fields_.Where();
  for (size_t i = 0; i < node.numStreamLists && node.streamLists != nullptr; ++i) {
    fields_.Begin(streams[i], std::format("{} stream {}", where, i));
    fields_.Read("size", node.streamLists[i].size);
    fields_.Read("stride", node.streamLists[i].stride);
  }
  fields_.Begin(*nodeObject_, where);

  // The elements (none when the converter could not decode the node's vertices: no vertex shader before it, or no
  // stream 0 data), interleaved into the CPU vertices.
  const json* elements = fields_.Optional("elements");
  if (elements != nullptr && elements->is_array() && !elements->empty()) {
    node.numElements = static_cast<uint32_t>(elements->size());
    node.elements = Make<sg::ndVertexElement_s>(elements->size());
    std::vector<const float*> values(elements->size(), nullptr);
    uint32_t floats = 0;
    for (size_t i = 0; i < elements->size() && node.elements != nullptr; ++i) {
      sg::ndVertexElement_s& element = node.elements[i];
      fields_.Begin((*elements)[i], std::format("{} element {}", where, i));
      if (const json* attribute = fields_.Need("attribute"); attribute != nullptr && (!attribute->is_string() || !AttributeUsage(attribute->get_ref<const std::string&>(), &element.usage, &element.usageIndex))) {
        fields_.Bad("attribute", "not an element's attribute name");
      }
      fields_.Read("components", element.numComponents);
      fields_.Read("offset_dwords", element.offsetDwords);
      fields_.Read("format", element.format);
      element.isSigned = fields_.Flag("signed");
      element.isInteger = fields_.Flag("integer");
      if (element.numComponents < 1 || element.numComponents > 4) {
        fields_.Bad("components", "not 1 to 4");
        continue;
      }
      element.offsetFloats = static_cast<uint16_t>(floats);
      floats += element.numComponents;
      if (const json* accessor = fields_.Need("accessor")) {
        values[i] = FloatAccessor(*accessor, "accessor", element.numComponents, vertexCount);
      }
    }
    node.vertexStride = floats * static_cast<uint32_t>(sizeof(float));
    node.vertices = Make<float>(size_t(vertexCount) * floats);
    for (size_t i = 0; i < values.size() && node.vertices != nullptr && node.elements != nullptr; ++i) {
      if (values[i] == nullptr) {
        continue;
      }
      const sg::ndVertexElement_s& element = node.elements[i];
      for (uint32_t v = 0; v < vertexCount; ++v) {
        std::memcpy(&node.vertices[size_t(v) * floats + element.offsetFloats], &values[i][size_t(v) * element.numComponents], element.numComponents * sizeof(float));
      }
    }
  }
  fields_.Begin(*nodeObject_, where);

  const json* targets = fields_.Optional("targets");
  if (targets != nullptr && targets->is_array() && !targets->empty()) {
    node.numTargets = static_cast<uint32_t>(targets->size());
    node.targets = Make<sg::ndVertexBufferTarget_s>(targets->size());
    for (size_t i = 0; i < targets->size() && node.targets != nullptr; ++i) {
      sg::ndVertexBufferTarget_s& target = node.targets[i];
      fields_.Begin((*targets)[i], std::format("{} target {}", where, i));
      target.name = MakeString(fields_.Text("name"));
      fields_.Read("stream", target.stream);
      if (const json* accessor = fields_.Need("accessor")) {
        target.deltas = reinterpret_cast<ml::mlVec*>(FloatAccessor(*accessor, "accessor", 3, vertexCount));
      }
    }
  }
  fields_.Begin(*nodeObject_, where);
}

void ModelBuilder::PixelShader(sg::ndPixelShader_s& node) {
  fields_.Read("flags", node.flags);
  const json& techniques = fields_.Array("techniques");
  node.numTechniques = static_cast<uint16_t>(std::min<size_t>(techniques.size(), UINT16_MAX));
  node.techniques = Make<uint64_t>(techniques.size());
  for (size_t t = 0; t < node.numTechniques && node.techniques != nullptr; ++t) {
    if (techniques[t].is_null()) {
      continue;  // the node has no shader for the technique
    }
    if (!techniques[t].is_object() || !ParseDigits(techniques[t].value("hash", json()), 16, &node.techniques[t])) {
      fields_.Bad("techniques", std::format("technique {} has no hash of 16 hex digits", t));
    }
  }
}

void ModelBuilder::ShaderParams(sg::ndShaderParams_s& node) {
  fields_.Read("grayscale_cutoff", node.grayScaleSolidCutoff);
  fields_.Read("flags", node.flags);
  uint8_t registers[3] = {};
  fields_.Read("colour_displacement_registers", registers);
  node.psConstReg_Offset = registers[0];
  node.psConstReg_Gain = registers[1];
  node.psConstReg_VelvetGain = registers[2];
  float parallax[2] = {};
  fields_.Read("parallax", parallax);
  node.parallaxScale = parallax[0];
  node.parallaxBias = parallax[1];
  fields_.Read("alpha_to_coverage", node.alphaToCoverageMode);
  fields_.Read("perturbation_scale_half", node.perturbationScale);
  const std::string where = fields_.Where();

  const json& layers = fields_.Array("layers");
  node.numLayers = static_cast<uint8_t>(std::min<size_t>(layers.size(), UINT8_MAX));
  node.layer = layers.empty() ? nullptr : Make<sg::ndShaderParamsLayer_s>(layers.size());
  for (size_t i = 0; i < node.numLayers && node.layer != nullptr; ++i) {
    fields_.Begin(layers[i], std::format("{} layer {}", where, i));
    fields_.Read("texture", node.layer[i].texture);
    fields_.Read("flags", node.layer[i].flags);
  }
  fields_.Begin(*nodeObject_, where);

  const json& displacements = fields_.Array("colour_displacement");
  node.colourDisplacementSize = static_cast<uint8_t>(std::min<size_t>(displacements.size(), UINT8_MAX));
  node.colourDisplacement = displacements.empty() ? nullptr : Make<sg::ndShaderParamsColourDisplacement_s>(displacements.size());
  static_assert(sizeof(sg::ndShaderParamsColourDisplacement_s) == 9 * sizeof(float));
  for (size_t i = 0; i < node.colourDisplacementSize && node.colourDisplacement != nullptr; ++i) {
    fields_.Values(displacements[i], "colour_displacement", &node.colourDisplacement[i].offset.x, 9);
  }

  const json& animations = fields_.Array("uv_animation");
  node.numUniqueUVSets = static_cast<uint8_t>(std::min<size_t>(animations.size(), UINT8_MAX));
  node.uniqueUVSetList = animations.empty() ? nullptr : Make<sg::ndShaderParamsUvAnimation_s>(animations.size());
  for (size_t i = 0; i < node.numUniqueUVSets && node.uniqueUVSetList != nullptr; ++i) {
    sg::ndShaderParamsUvAnimation_s& out = node.uniqueUVSetList[i];
    fields_.Begin(animations[i], std::format("{} uv animation {}", where, i));
    fields_.Read("scroll_u", out.scrollU);
    fields_.Read("scroll_v", out.scrollV);
    fields_.Read("rotation", out.rotation);
    fields_.Read("a", out.a);
    fields_.Read("b", out.b);
    fields_.Read("register", out.reg);
  }
  fields_.Begin(*nodeObject_, where);
}

void ModelBuilder::RigidIndex(sg::ndRigidIndex_s& node) {
  const json& joints = fields_.Array("joints");
  node.numJoints = static_cast<uint16_t>(std::min<size_t>(joints.size(), UINT16_MAX));
  node.joints = joints.empty() ? nullptr : Make<uint16_t>(joints.size());
  if (node.joints != nullptr) {
    fields_.Values(joints, "joints", node.joints.get(), node.numJoints);
  }
}

void ModelBuilder::Geometry(sg::ndGeometry_s& node) {
  const std::string primitive = fields_.Text("primitive");
  if (primitive != "strip" && primitive != "list") {
    fields_.Bad("primitive", "not \"strip\" or \"list\"");
  }
  node.primitiveType = primitive == "strip" ? sg::kPrimitiveStrip : 0;
  fields_.Read("index_count", node.numIndices);
  fields_.Read("primitives", node.numPrimitives);
  fields_.Read("flags", node.flags);
  fields_.Read("user_vertex_count", node.numUserVertices);
  fields_.Read("centre", node.centre);
  fields_.Read("lod_distances", node.lodDistances);
  fields_.Read("tessellation", node.tessellationParams);
  fields_.Read("tessellation_ramp", node.tessellationRamp);
  fields_.Read("shadow_trim", node.shadowTrim);
  const std::string where = fields_.Where();
  const json& switches = fields_.Array("switches");
  if (switches.size() > sg::kGeometryMaxSwitches) {
    fields_.Bad("switches", std::format("more than {}", sg::kGeometryMaxSwitches));
  }
  node.numSwitchConditions = static_cast<uint8_t>(std::min<size_t>(switches.size(), sg::kGeometryMaxSwitches));
  for (size_t i = 0; i < node.numSwitchConditions; ++i) {
    fields_.Begin(switches[i], std::format("{} switch {}", where, i));
    fields_.Read("id", node.switchIds[i]);
    fields_.Read("value", node.switchValues[i]);
  }
  fields_.Begin(*nodeObject_, where);
  node.mesh = sg::kNoMesh;
  if (const json* mesh = fields_.Optional("mesh")) {
    fields_.Value(*mesh, "mesh", node.mesh);
  }
  // The node's own list, or its levels of detail.
  if (const json* indices = fields_.Optional("indices")) {
    uint32_t count = 0;
    node.indices = IndexAccessor(*indices, "indices", &count);
    if (count != node.numIndices) {
      fields_.Bad("indices", std::format("{} indices, not index_count {}", count, node.numIndices));
    }
  }
  if (const json* lods = fields_.Optional("lods"); lods != nullptr && lods->is_array()) {
    for (size_t i = 0; i < lods->size(); ++i) {
      fields_.Begin((*lods)[i], std::format("{} lod {}", where, i));
      uint32_t level = 0;
      fields_.Read("level", level);
      if (level >= sg::kGeometryLodLevels) {
        fields_.Bad("level", "past the last level");
        continue;
      }
      sg::ndGeometryLod_s& lod = node.lods[level];
      fields_.Read("count", lod.numIndices);
      fields_.Read("shadow_trim", lod.shadowTrim);
      if (const json* accessor = fields_.Need("accessor")) {
        uint32_t count = 0;
        lod.indices = IndexAccessor(*accessor, "accessor", &count);
        if (count != lod.numIndices) {
          fields_.Bad("accessor", std::format("{} indices, not count {}", count, lod.numIndices));
        }
      }
    }
    fields_.Begin(*nodeObject_, where);
  }
}

sg::ndGroup_s* ModelBuilder::Node(const json& object, uint32_t index) {
  nodeObject_ = &object;
  fields_.Begin(object, std::format("nodes[{}]", index));
  const std::string name = fields_.Text("type");
  const auto found = std::find(std::begin(kNodeTypeNames), std::end(kNodeTypeNames), name);
  if (found == std::end(kNodeTypeNames)) {
    fields_.Bad("type", "not a draw node type");
    return nullptr;
  }
  const uint8_t type = static_cast<uint8_t>(found - std::begin(kNodeTypeNames));
  fields_.Begin(object, std::format("nodes[{}] ({})", index, name));
  sg::ndGroup_s* node = nullptr;
  switch (type) {
    case sg::kNodeGroup: node = Make<sg::ndGroup_s>(); break;
    case sg::kNodeVertexShader: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndVertexShader_s>()); break;
    case sg::kNodeVertexBuffer: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndVertexBuffer_s>()); break;
    case sg::kNodePixelShader: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndPixelShader_s>()); break;
    case sg::kNodeShaderParams: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndShaderParams_s>()); break;
    case sg::kNodeRigidIndex: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndRigidIndex_s>()); break;
    case sg::kNodeGeometry: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndGeometry_s>()); break;
    default: node = reinterpret_cast<sg::ndGroup_s*>(Make<sg::ndFurGeometry_s>()); break;
  }
  if (node == nullptr) {
    return nullptr;
  }
  node->type = type;
  fields_.Read("pass_mask", node->passMask);
  fields_.Read("id", node->id);
  switch (type) {
    case sg::kNodeVertexShader: VertexShader(*reinterpret_cast<sg::ndVertexShader_s*>(node)); break;
    case sg::kNodeVertexBuffer: VertexBuffer(*reinterpret_cast<sg::ndVertexBuffer_s*>(node)); break;
    case sg::kNodePixelShader: PixelShader(*reinterpret_cast<sg::ndPixelShader_s*>(node)); break;
    case sg::kNodeShaderParams: ShaderParams(*reinterpret_cast<sg::ndShaderParams_s*>(node)); break;
    case sg::kNodeRigidIndex: RigidIndex(*reinterpret_cast<sg::ndRigidIndex_s*>(node)); break;
    case sg::kNodeGeometry: Geometry(*reinterpret_cast<sg::ndGeometry_s*>(node)); break;
    case sg::kNodeFurGeometry: FurGeometry(*reinterpret_cast<sg::ndFurGeometry_s*>(node)); break;
    default: break;
  }
  return node;
}

void ModelBuilder::FurGeometry(sg::ndFurGeometry_s& node) {
  Geometry(node.geometry);
  const json* shells = fields_.Need("fur");
  if (shells == nullptr) {
    return;
  }
  const std::string where = fields_.Where();
  fields_.Begin(*shells, where + " fur");
  fields_.Read("base_texture", node.baseTexture);
  fields_.Read("shell_normal_texture", node.shellNormalTexture);
  fields_.Read("shell_texture", node.shellTexture);
  fields_.Read("hair_length", node.hairLength);
  fields_.Read("flags", node.furFlags);
  fields_.Begin(*nodeObject_, where);
}

// A cull tree node and its children: type 2 a box (min, max), its target draw nodes by index.
sg::ndVisGroup_s* ModelBuilder::CullNode(const json& object, sg::ndVisGroup_s* parent, uint32_t depth) {
  fields_.Begin(object, std::format("cull_tree depth {}", depth));
  uint8_t type = 0;
  fields_.Read("type", type);
  sg::ndVisGroup_s* node = nullptr;
  if (type == sg::kVisAABB) {
    sg::ndVisGroupAABB_s* box = Make<sg::ndVisGroupAABB_s>();
    if (box == nullptr) {
      return nullptr;
    }
    fields_.Read("min", box->boundsMin);
    fields_.Read("max", box->boundsMax);
    node = &box->grp;
  } else {
    node = Make<sg::ndVisGroup_s>();
    if (node == nullptr) {
      return nullptr;
    }
  }
  node->type = type;
  node->parent = parent;
  const json& targets = fields_.Array("targets");
  node->targetNodeIdListSize = static_cast<uint16_t>(std::min<size_t>(targets.size(), UINT16_MAX));
  node->targetNodeIdList = targets.empty() ? nullptr : Make<uint16_t>(targets.size());
  if (node->targetNodeIdList != nullptr) {
    fields_.Values(targets, "targets", node->targetNodeIdList.get(), node->targetNodeIdListSize);
  }
  const json& children = fields_.Array("children");
  sg::ndVisGroup_s* last = nullptr;
  for (const json& child : children) {
    sg::ndVisGroup_s* made = CullNode(child, node, depth + 1);
    if (made == nullptr) {
      return nullptr;
    }
    (last == nullptr ? node->child : last->sibling) = made;
    last = made;
  }
  return node;
}

// The content root a request's file is under: its file less the index row's path ('/' separated).
std::filesystem::path ContentRootOf(const LoadRequest& request) {
  std::filesystem::path root = request.file;
  for (size_t at = 0; at != std::string::npos; at = request.row.file.find('/', at + 1)) {
    root = root.parent_path();
  }
  return root;
}

// A texture unit: per texture a texture of the model's own caff (its "inner" asset index: the texture asset
// "<model>#<inner>", loaded now through the texture loader) or a shared texture by its name (opened by meInitModel). A
// model made for a mod from an installed one (assets/asset_made.h) says whose its inner textures are with "model".
void ModelBuilder::TextureUnit(const json& textures, std::string_view where, sg::dbModelTextureUnit_s& unit) {
  if (!textures.is_array()) {
    fields_.Bad(where, "not an array");
    return;
  }
  unit.numTextures = static_cast<uint32_t>(textures.size());
  if (textures.empty()) {
    return;
  }
  unit.textureHeaders = Make<Ptr<db::dbTexture_s>>(textures.size());
  unit.textureAssetId = Make<Ptr<uint8_t>>(textures.size());
  for (size_t i = 0; i < textures.size() && unit.textureHeaders != nullptr && unit.textureAssetId != nullptr; ++i) {
    const json& entry = textures[i];
    if (const auto name = entry.find("name"); name != entry.end() && name->is_string()) {
      unit.textureAssetId[i] = reinterpret_cast<uint8_t*>(MakeString(name->get_ref<const std::string&>()));
      continue;
    }
    const auto inner = entry.find("inner");
    if (inner == entry.end() || !inner->is_number_unsigned()) {
      fields_.Bad(where, std::format("texture {} names neither a shared texture nor one of the model's own", i));
      continue;
    }
    const auto owner = entry.find("model");
    const std::string& model = owner != entry.end() && owner->is_string() ? owner->get_ref<const std::string&>() : request_.row.SourceName();
    const std::string asset = std::format("{}#{}", model, inner->get<uint32_t>());
    const int32_t row = request_.index.FindName(asset);
    if (row < 0 || request_.index.Row(static_cast<uint32_t>(row)).file.empty()) {
      fields_.Bad(where, std::format("texture {} is {}, which the install has no file for", i, asset));
      continue;
    }
    const IndexRow& textureRow = request_.index.Row(static_cast<uint32_t>(row));
    const std::filesystem::path file = ContentRootOf(request_) / textureRow.file;
    Loaded loaded;
    std::string why;
    if (!kLoaderTexture.load(LoadRequest{textureRow, file, request_.index}, loaded, &why)) {
      fields_.Bad(where, std::format("texture {} ({}) does not load: {}", i, asset, why));
      continue;
    }
    unit.textureHeaders[i] = static_cast<db::dbTexture_s*>(loaded.data);
    blocks_.textures.push_back(loaded);
  }
}

sg::dbScenegraph_s* ModelBuilder::Scenegraph(const json& ext) {
  sg::dbScenegraph_s* scenegraph = Make<sg::dbScenegraph_s>();
  if (scenegraph == nullptr) {
    return nullptr;
  }
  // The draw nodes, then their tree: each node's children by their place in "nodes", in sibling order.
  fields_.Begin(ext, "the scene graph");
  const json& nodes = fields_.Array("nodes");
  std::vector<sg::ndGroup_s*> made(nodes.size(), nullptr);
  for (size_t i = 0; i < nodes.size(); ++i) {
    made[i] = Node(nodes[i], static_cast<uint32_t>(i));
    if (made[i] == nullptr) {
      return nullptr;
    }
  }
  for (size_t i = 0; i < nodes.size(); ++i) {
    fields_.Begin(nodes[i], std::format("nodes[{}]", i));
    sg::ndGroup_s* last = nullptr;
    for (const json& child : fields_.Array("children")) {
      uint32_t at = 0;
      fields_.Value(child, "children", at);
      if (at >= made.size() || at <= i || made[at]->parent != nullptr) {
        fields_.Bad("children", std::format("{} is not a node after it that no other node holds", at));
        continue;
      }
      made[at]->parent = made[i];
      (last == nullptr ? made[i]->child : last->sibling) = made[at];
      last = made[at];
    }
  }
  scenegraph->sgRoot = made.empty() ? nullptr : made[0];

  fields_.Begin(ext, "the scene graph");
  if (const json* cull = fields_.Optional("cull_tree")) {
    scenegraph->visRoot = CullNode(*cull, nullptr, 0);
    fields_.Begin(ext, "the scene graph");
  }
  if (const json* textures = fields_.Need("textures")) {
    TextureUnit(*textures, "textures", scenegraph->textureList);
  }
  if (const json* names = fields_.Need("texture_slot_names")) {
    scenegraph->textureMapping = MakeStrings(*names, "texture_slot_names", &scenegraph->textureMappingSize);
  }
  fields_.Read("num_joints", scenegraph->numJoints);
  // The blend shape units: their targets' names (and their words, 0 in every model).
  const json& units = fields_.Array("blend_shape_units");
  scenegraph->blendShapeListSize = static_cast<int32_t>(units.size());
  scenegraph->blendShapeList = units.empty() ? nullptr : Make<sg::dbBlendShapeUnit_s>(units.size());
  for (size_t i = 0; i < units.size() && scenegraph->blendShapeList != nullptr; ++i) {
    sg::dbBlendShapeUnit_s& unit = scenegraph->blendShapeList[i];
    unit.targetNames = MakeStrings(units[i], "blend_shape_units", &unit.numTargets);
    unit.targetWords = Make<uint32_t>(static_cast<size_t>(unit.numTargets));
  }
  ShaderConstants(ext, "vertex_constants", scenegraph->customVsConstList, scenegraph->customVsConstListSize);
  fields_.Read("vertex_constant_base", scenegraph->vsConstBase);
  ShaderConstants(ext, "pixel_constants", scenegraph->customPsConstList, scenegraph->customPsConstListSize);
  fields_.Read("pixel_constant_base", scenegraph->psConstBase);
  if (const json* names = fields_.Need("techniques")) {
    scenegraph->shaderContextMapping = MakeStrings(*names, "techniques", &scenegraph->shaderContextMappingSize);
  }
  fields_.Read("draw_node_count", scenegraph->visArraySize);
  if (const json* names = fields_.Need("colour_displacements")) {
    scenegraph->colourDisplacementNameMapping = MakeStrings(*names, "colour_displacements", &scenegraph->colourDisplacementNameMappingSize);
  }
  Bits(ext, *scenegraph);
  fields_.Read("num_extended_joints", scenegraph->numExtendedJoints);
  fields_.Read("vertex_buffer_list_size", scenegraph->vertexBufferListSize);
  fields_.Read("index_buffer_list_size", scenegraph->indexBufferListSize);
  fields_.Read("vertex_declaration_list_size", scenegraph->vertexDeclarationListSize);
  fields_.Read("max_blend_shape_influences", scenegraph->maxNumBlendShapeInfluences);
  fields_.Read("flags", scenegraph->flags);
  float constraint[2] = {};
  fields_.Read("fur_physics_constraint", constraint);
  scenegraph->furPhysicsSphereConstraintOffset = constraint[0];
  scenegraph->furPhysicsSphereConstraintRadius = constraint[1];
  Membranes(ext, *scenegraph);
  return scenegraph;
}

// The membrane units (membrane_units, model converter 10 on; an older install has none): each unit's type, stiffness,
// joints, constraints (two joint indices each) and triangles (three each); each joint's vertices ({draw node, vertex}
// pairs), rest position, triangles, fixed flag, pose joint weights, stiffness and distance.
void ModelBuilder::Membranes(const json& ext, sg::dbScenegraph_s& scenegraph) {
  const json* found = fields_.Optional("membrane_units");
  if (found == nullptr || !found->is_array() || found->empty()) {
    return;
  }
  const json& units = *found;
  const auto u16s = [this](std::string_view field, size_t multiple, uint32_t* count) -> uint16_t* {
    const json& values = fields_.Array(field);
    *count = static_cast<uint32_t>(values.size() / multiple);
    if (values.size() % multiple != 0) {
      fields_.Bad(field, std::format("not a multiple of {} numbers", multiple));
    }
    uint16_t* out = values.empty() ? nullptr : Make<uint16_t>(values.size());
    for (size_t i = 0; i < values.size() && out != nullptr; ++i) {
      fields_.Value(values[i], field, out[i]);
    }
    return out;
  };
  sg::dbScenegraphMembraneUnit_s* list = Make<sg::dbScenegraphMembraneUnit_s>(units.size());
  if (list == nullptr) {
    return;
  }
  for (size_t u = 0; u < units.size(); ++u) {
    sg::dbScenegraphMembraneUnit_s& unit = list[u];
    const std::string where = std::format("membrane_units[{}]", u);
    fields_.Begin(units[u], where);
    fields_.Read("type", unit.type);
    fields_.Read("stiffness", unit.stiffness);
    uint16_t* constraints = u16s("constraints", 2, &unit.constraintCount);
    unit.constraints = constraints;
    uint16_t* triangles = u16s("triangles", 3, &unit.triangleCount);
    unit.triangles = triangles;
    const json& joints = fields_.Array("joints");
    unit.jointCount = static_cast<uint32_t>(joints.size());
    sg::dbScenegraphMembraneJoint_s* jointList = joints.empty() ? nullptr : Make<sg::dbScenegraphMembraneJoint_s>(joints.size());
    unit.joints = jointList;
    for (size_t j = 0; j < joints.size() && jointList != nullptr; ++j) {
      sg::dbScenegraphMembraneJoint_s& joint = jointList[j];
      fields_.Begin(joints[j], std::format("{}.joints[{}]", where, j));
      fields_.Read("position", joint.position);
      fields_.Read("fixed", joint.fixed);
      fields_.Read("stiffness", joint.stiffness);
      fields_.Read("max_distance", joint.maxDistance);
      uint32_t pairs = 0;
      const json& vertices = fields_.Array("vertices");
      pairs = static_cast<uint32_t>(vertices.size() / 2);
      sg::dbScenegraphMembraneVertex_s* vertexList = pairs == 0 ? nullptr : Make<sg::dbScenegraphMembraneVertex_s>(pairs);
      for (uint32_t v = 0; v < pairs && vertexList != nullptr; ++v) {
        fields_.Value(vertices[v * 2], "vertices", vertexList[v].node);
        fields_.Value(vertices[v * 2 + 1], "vertices", vertexList[v].offset);
      }
      joint.vertices = vertexList;
      joint.vertexCount = static_cast<int32_t>(pairs);
      uint32_t triangleCount = 0;
      uint16_t* jointTriangles = u16s("triangles", 1, &triangleCount);
      joint.triangles = jointTriangles;
      joint.triangleCount = static_cast<int32_t>(triangleCount);
      const json& weights = fields_.Array("weights");
      sg::dbScenegraphMembraneWeight_s* weightList = weights.empty() ? nullptr : Make<sg::dbScenegraphMembraneWeight_s>(weights.size());
      for (size_t w = 0; w < weights.size() && weightList != nullptr; ++w) {
        if (!weights[w].is_array() || weights[w].size() != 2) {
          fields_.Bad("weights", "not [joint, weight] pairs");
          break;
        }
        fields_.Value(weights[w][0], "weights", weightList[w].joint);
        fields_.Value(weights[w][1], "weights", weightList[w].weight);
      }
      joint.weights = weightList;
      joint.weightCount = static_cast<int32_t>(weights.size());
    }
  }
  scenegraph.membraneUnitList = list;
  scenegraph.membraneUnitListSize = static_cast<int32_t>(units.size());
  fields_.Begin(ext, "the scene graph");
}

// A constant table: each constant's name, register count and register.
void ModelBuilder::ShaderConstants(const json& ext, std::string_view field, Ptr<sg::dbCustomShaderConst_s>& list, int32_t& count) {
  const json& entries = fields_.Array(field);
  count = static_cast<int32_t>(entries.size());
  list = entries.empty() ? nullptr : Make<sg::dbCustomShaderConst_s>(entries.size());
  for (size_t i = 0; i < entries.size() && list != nullptr; ++i) {
    sg::dbCustomShaderConst_s& constant = list[i];
    fields_.Begin(entries[i], std::format("{}[{}]", field, i));
    const std::string name = fields_.Text("name");
    if (name.size() >= sg::kShaderConstNameSize) {
      fields_.Bad("name", std::format("longer than {} characters", sg::kShaderConstNameSize - 1));
    } else {
      std::memcpy(constant.name, name.data(), name.size());
    }
    fields_.Read("count", constant.count);
    fields_.Read("register", constant.reg);
  }
  fields_.Begin(ext, "the scene graph");
}

// The bit units (break pieces): each one's joints, place, box, name and last three words.
void ModelBuilder::Bits(const json& ext, sg::dbScenegraph_s& scenegraph) {
  const json& bits = fields_.Array("bits");
  scenegraph.bitUnitListSize = static_cast<int32_t>(bits.size());
  scenegraph.bitUnitList = bits.empty() ? nullptr : Make<sg::dbBitUnit_s>(bits.size());
  for (size_t i = 0; i < bits.size() && scenegraph.bitUnitList != nullptr; ++i) {
    sg::dbBitUnit_s& bit = scenegraph.bitUnitList[i];
    fields_.Begin(bits[i], std::format("bits[{}]", i));
    fields_.Read("original_joint", bit.originalJoint);
    fields_.Read("mapped_joint", bit.mappedJoint);
    fields_.Read("position", bit.position);
    fields_.Read("pivot", bit.pivot);
    fields_.Read("box_min", bit.boxMin);
    fields_.Read("box_max", bit.boxMax);
    const std::string identifier = fields_.Text("identifier");
    bit.identifier = identifier.empty() ? nullptr : MakeString(identifier);
    fields_.Read("tail", bit.unknown_3C);
  }
  fields_.Begin(ext, "the scene graph");
}

db::dbLocator_s* ModelBuilder::Locators(const json& locators) {
  db::dbLocator_s* out = Make<db::dbLocator_s>();
  if (out == nullptr) {
    return nullptr;
  }
  if (!locators.is_array()) {
    fields_.Bad("locators", "not an array");
    return out;
  }
  out->numLocators = static_cast<uint32_t>(locators.size());
  out->units = locators.empty() ? nullptr : Make<db::dbLocatorUnit_s>(locators.size());
  for (size_t i = 0; i < locators.size() && out->units != nullptr; ++i) {
    db::dbLocatorUnit_s& unit = out->units[i];
    fields_.Begin(locators[i], std::format("locators[{}]", i));
    fields_.Read("id", unit.id);
    fields_.Read("joint", unit.joint);
    if (const json* matrix = fields_.Need("matrix")) {
      fields_.Values(*matrix, "matrix", &unit.mtx[0][0], 12);
    }
  }
  return out;
}

db::dbModelVolumeList_s* ModelBuilder::Volumes(const json& object) {
  db::dbModelVolumeList_s* out = Make<db::dbModelVolumeList_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "volumes");
  fields_.Read("cull_radius", out->cullRadius);
  const json& volumes = fields_.Array("volumes");
  out->count = static_cast<int32_t>(volumes.size());
  out->volumes = volumes.empty() ? nullptr : Make<db::dbModelVolumeRecord_s>(volumes.size());
  for (size_t i = 0; i < volumes.size() && out->volumes != nullptr; ++i) {
    db::dbModelVolumeRecord_s& record = out->volumes[i];
    db::dbModelVolume_s& unit = record.unit;
    fields_.Begin(volumes[i], std::format("volumes[{}]", i));
    const std::string type = fields_.Text("type");
    fields_.Read("switch", unit.switchId);
    fields_.Read("surface_mask", unit.surfaceMask);
    fields_.Read("joint", unit.joint);
    fields_.Read("surface_flags", unit.surfaceFlags);
    fields_.Read("surface_type", unit.surfaceType);
    fields_.Read("radius", unit.radius);
    if (type == "sphere" || type == "sphere_with_material") {
      unit.type = type == "sphere" ? db::kVolumeTypeSphere : db::kVolumeTypeWithMaterial;
      fields_.Read("centre", record.sphere.centre);
      if (unit.type == db::kVolumeTypeWithMaterial) {
        fields_.Read("material", record.sphere.material);
      }
    } else if (type == "cylinder") {
      unit.type = db::kVolumeTypeCylinder;
      fields_.Read("height", record.cylinder.height);
      fields_.Read("base", record.cylinder.base);
      fields_.Read("axis", record.cylinder.axis);
    } else {
      fields_.Bad("type", "not \"sphere\", \"sphere_with_material\" or \"cylinder\"");
    }
    // The readers that still step from record to record by size (docs/native_progress_assets.md, Models) step by the
    // array's records; the last has size 0, as on the console.
    unit.size = i + 1 < volumes.size() ? static_cast<uint8_t>(db::kModelVolumeRecordBytes) : 0;
  }
  return out;
}

db::dbExtent_s* ModelBuilder::Extent(const json& object) {
  db::dbExtent_s* out = Make<db::dbExtent_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "extent");
  fields_.Read("proximity_sphere_radius", out->proximitySphereRadius);
  fields_.Read("bounding_sphere_centre", out->boundingSphereCentre);
  fields_.Read("bounding_sphere_radius", out->boundingSphereRadius);
  fields_.Read("bounding_cylinder_offset", out->boundingCylinderOffset);
  fields_.Read("bounding_cylinder_height", out->boundingCylinderHeight);
  fields_.Read("bounding_cylinder_radius", out->boundingCylinderRadius);
  fields_.Read("bounding_box_min", out->boundingBoxMin);
  fields_.Read("bounding_box_max", out->boundingBoxMax);
  return out;
}

// The joint map: 77 entries (76 in the older exports, the last then none).
db::dbJointMap_s* ModelBuilder::JointMap(const json& map) {
  db::dbJointMap_s* out = Make<db::dbJointMap_s>();
  if (out == nullptr) {
    return nullptr;
  }
  std::memset(out->joints, db::kNoJointMapEntry, sizeof(out->joints));
  if (!map.is_array() || map.size() > db::kJointMapReferences) {
    fields_.Bad("joint_map", std::format("not an array of at most {} joints", db::kJointMapReferences));
    return out;
  }
  fields_.Values(map, "joint_map", out->joints, map.size());
  return out;
}

db::dbModelSwitches_s* ModelBuilder::Switches(const json& object) {
  db::dbModelSwitches_s* out = Make<db::dbModelSwitches_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "switches");
  fields_.Read("count", out->numSwitches);
  fields_.Read("unknown_01", out->unknown_01);
  if (out->numSwitches > db::kModelMaxSwitches) {
    fields_.Bad("count", std::format("more than {} switches", db::kModelMaxSwitches));
    return out;
  }
  for (const json& present : fields_.Array("present")) {
    uint32_t index = 0;
    fields_.Value(present, "present", index);
    if (index >= out->numSwitches) {
      fields_.Bad("present", std::format("switch {} is past the count", index));
      continue;
    }
    out->present[index >> 3] = static_cast<uint8_t>(out->present[index >> 3] | (1u << (index & 7u)));
  }
  return out;
}

db::dbLightVolumes_s* ModelBuilder::Lights(const json& object) {
  db::dbLightVolumes_s* out = Make<db::dbLightVolumes_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "lights");
  if (const json* textures = fields_.Need("textures")) {
    TextureUnit(*textures, "lights textures", out->textures);
  }
  const json& lights = fields_.Array("lights");
  out->numLights = static_cast<int32_t>(lights.size());
  out->lights = lights.empty() ? nullptr : Make<db::dbLightVolume_s>(lights.size());
  for (size_t i = 0; i < lights.size() && out->lights != nullptr; ++i) {
    db::dbLightVolume_s& light = out->lights[i];
    fields_.Begin(lights[i], std::format("lights[{}]", i));
    fields_.Read("type", light.type);
    fields_.Read("position", light.position);
    fields_.Read("radius", light.radius);
    fields_.Read("colour", light.colour);
    fields_.Read("joint", light.joint);
    fields_.Read("direction", light.direction);
    fields_.Read("up", light.up);
    fields_.Read("fov", light.fov);
    fields_.Read("attenuation_distance", light.attenuationDistance);
    fields_.Read("is_main", light.isMain);
    fields_.Read("colour_texture", light.colourTexture);
    fields_.Read("noise_texture", light.noiseTexture);
    fields_.Read("animation_duration", light.animationDurationSecs);
    fields_.Read("animation_timestep", light.animationTimestepSecs);
    const json& keys = fields_.Array("keyframed_intensity");
    light.numKeyframes = static_cast<uint32_t>(keys.size());
    light.keyframedIntensity = keys.empty() ? nullptr : Make<float>(keys.size());
    if (light.keyframedIntensity != nullptr) {
      fields_.Values(keys, "keyframed_intensity", light.keyframedIntensity.get(), keys.size());
    }
  }
  return out;
}

// An enum field by its name among names (the glb writes the PDB's names without their prefix).
template <typename E, size_t N>
E ModelBuilder::EnumByName(std::string_view field, const char* const (&names)[N]) {
  const std::string name = fields_.Text(field);
  for (size_t i = 0; i < N; ++i) {
    if (name == names[i]) {
      return static_cast<E>(i);
    }
  }
  if (!name.empty()) {
    fields_.Bad(field, std::format("\"{}\" is no name of its kind", name));
  }
  return static_cast<E>(0);
}

// A list of node indices (entry, exit or event points), each a node of the path.
Ptr<int32_t> ModelBuilder::NodeIndexList(std::string_view field, int32_t nodes, int32_t& count) {
  const json& list = fields_.Array(field);
  count = static_cast<int32_t>(list.size());
  int32_t* out = list.empty() ? nullptr : Make<int32_t>(list.size());
  for (size_t i = 0; out != nullptr && i < list.size(); ++i) {
    fields_.Value(list[i], field, out[i]);
    if (out[i] < 0 || out[i] >= nodes) {
      fields_.Bad(field, std::format("{} is no node of the {}", out[i], nodes));
    }
  }
  return out;
}

// The vertex path: the nodes first, so that their links (node indices in the glb) become pointers into the record's
// node list; then the paths and the point lists.
db::dbVertexPath_s* ModelBuilder::VertexPath(const json& object) {
  db::dbVertexPath_s* out = Make<db::dbVertexPath_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "vertex_path");
  fields_.Read("version_id", out->versionId);
  const json& nodes = fields_.Array("nodes");
  const json& paths = fields_.Array("paths");
  out->vertexNodeListSize = static_cast<int32_t>(nodes.size());
  out->vertexNodeList = nodes.empty() ? nullptr : Make<db::dbVertexPathNode_s>(nodes.size());
  out->vertexPathListSize = static_cast<int32_t>(paths.size());
  out->vertexPathList = paths.empty() ? nullptr : Make<db::dbVertexPathInfo_s>(paths.size());
  out->entryPointNodeIdxList = NodeIndexList("entry_points", out->vertexNodeListSize, out->entryPointNodeIdxListSize);
  out->exitPointNodeIdxList = NodeIndexList("exit_points", out->vertexNodeListSize, out->exitPointNodeIdxListSize);
  out->eventPointNodeIdxList = NodeIndexList("event_points", out->vertexNodeListSize, out->eventPointNodeIdxListSize);
  db::dbVertexPathNode_s* const list = out->vertexNodeList;
  // A node index of the glb as a pointer to its node: -1 is null, anything else must be a node of the path.
  const auto nodeAt = [&](int32_t index, std::string_view field) -> db::dbVertexPathNode_s* {
    if (index == -1) {
      return nullptr;
    }
    if (index < 0 || index >= out->vertexNodeListSize) {
      fields_.Bad(field, std::format("{} is no node of the {}", index, out->vertexNodeListSize));
      return nullptr;
    }
    return list + index;
  };
  for (size_t i = 0; i < nodes.size() && list != nullptr; ++i) {
    db::dbVertexPathNode_s& node = list[i];
    fields_.Begin(nodes[i], std::format("vertex_path nodes[{}]", i));
    node.type = EnumByName<db::dbVertexPathNodeType_e>("type", db::kVertexPathNodeTypeNames);
    node.pathType = EnumByName<db::dbVertexPathType_e>("path_type", db::kVertexPathTypeNames);
    node.size = EnumByName<db::dbVertexPathSize_e>("size", db::kVertexPathSizeNames);
    fields_.Read("tier", node.tier);
    fields_.Read("path_id", node.pathId);
    fields_.Read("event_id", node.eventId);
    fields_.Read("pos", node.pos);
    fields_.Read("normal", node.normal);
    fields_.Read("distance_to_dest", node.distanceToDest);
    if (node.pathId >= paths.size()) {
      fields_.Bad("path_id", std::format("{} is no path of the {}", node.pathId, paths.size()));
    }
    const json& connected = fields_.Array("connected");
    node.connectedNodePtrListSize = static_cast<int32_t>(connected.size());
    Ptr<db::dbVertexPathNode_s>* links = connected.empty() ? nullptr : Make<Ptr<db::dbVertexPathNode_s>>(connected.size());
    node.connectedNodePtrList = links;
    for (size_t k = 0; links != nullptr && k < connected.size(); ++k) {
      int32_t index = -1;
      fields_.Value(connected[k], "connected", index);
      links[k] = nodeAt(index, "connected");
    }
    int32_t transition = -1;
    fields_.Read("tier_transition", transition);
    node.tierTransitionNodePtr = nodeAt(transition, "tier_transition");
  }
  for (size_t i = 0; i < paths.size() && out->vertexPathList != nullptr; ++i) {
    db::dbVertexPathInfo_s& path = out->vertexPathList[i];
    fields_.Begin(paths[i], std::format("vertex_path paths[{}]", i));
    fields_.Read("maya_path_id", path.mayaPathId);
    path.pathType = EnumByName<db::dbVertexPathType_e>("path_type", db::kVertexPathTypeNames);
    path.pathSize = EnumByName<db::dbVertexPathSize_e>("path_size", db::kVertexPathSizeNames);
    fields_.Read("perch_points", path.numPerchPoints);
    fields_.Read("tier", path.tier);
    fields_.Read("entry_points", path.numEntryPoints);
    fields_.Read("exit_points", path.numExitPoints);
  }
  return out;
}

// The garden setup: the ground's vertex records from an accessor a field, and the three lists of meshes.
db::dbGardenSetup_s* ModelBuilder::GardenSetup(const json& object) {
  using Perimeter = db::dbGardenPerimeterVertex_s;
  using LongGrass = db::dbGardenLongGrassVertex_s;
  using Water = db::dbGardenWaterVertex_s;
  using Vertex = db::dbGardenSetupVertex_s;
  constexpr size_t kFloat = sizeof(float);
  constexpr uint32_t kMaxRowStride = 1024;
  static constexpr MeshElement kPerimeter[] = {{"position", offsetof(Perimeter, position) / kFloat, 3}, {"normal", offsetof(Perimeter, normal) / kFloat, 3}, {"binormal", offsetof(Perimeter, binormal) / kFloat, 3}, {"tangent", offsetof(Perimeter, tangent) / kFloat, 3}, {"texcoord0", offsetof(Perimeter, texCoord0) / kFloat, 1}, {"texcoord1", offsetof(Perimeter, texCoord1) / kFloat, 1}, {"texcoord2", offsetof(Perimeter, texCoord2) / kFloat, 2}, {"colour", offsetof(Perimeter, colour) / kFloat, 4}};
  static constexpr MeshElement kLongGrass[] = {{"position", offsetof(LongGrass, position) / kFloat, 3}, {"normal", offsetof(LongGrass, normal) / kFloat, 3}, {"texcoord0", offsetof(LongGrass, texCoord0) / kFloat, 4}, {"texcoord1", offsetof(LongGrass, texCoord1) / kFloat, 2}};
  static constexpr MeshElement kWater[] = {{"position", offsetof(Water, position) / kFloat, 3}};
  static constexpr std::pair<std::string_view, float Vertex::*> kFields[] = {{"height", &Vertex::height}, {"undried", &Vertex::undried}, {"long_grass", &Vertex::longGrass}, {"grass", &Vertex::grass}, {"snow", &Vertex::snow}, {"sand", &Vertex::sand}};
  db::dbGardenSetup_s* out = Make<db::dbGardenSetup_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "garden_setup");
  // A setup the installer found no vertex records for (the race track's perimeter: 0 along a side) keeps none, as the
  // console's record points at none it could read; only a garden's background has them, which the ground reads.
  uint32_t side = 0;
  fields_.Read("row_stride", side);
  const json* const values = side != 0 && side <= kMaxRowStride ? fields_.Need("fields") : nullptr;
  const json& perimeter = fields_.Array("perimeter");
  const json& longGrass = fields_.Array("long_grass");
  const json& water = fields_.Array("water");
  out->rowStride = static_cast<int32_t>(side);
  Vertex* const vertices = values != nullptr ? Make<Vertex>(size_t(side) * side) : nullptr;
  out->vertices = vertices;
  if (values != nullptr) {
    fields_.Begin(*values, "garden_setup fields");
    for (const auto& [name, member] : kFields) {
      const json* const accessor = fields_.Need(name);
      const float* const numbers = accessor != nullptr ? FloatAccessor(*accessor, name, 1, side * side) : nullptr;
      for (uint32_t i = 0; numbers != nullptr && vertices != nullptr && i < side * side; ++i) {
        vertices[i].*member = numbers[i];
      }
    }
  }
  out->perimeterMeshes = GardenMeshes(perimeter, "perimeter", kPerimeter, sizeof(Perimeter) / kFloat, true, out->perimeterCount);
  out->patchMeshes = GardenMeshes(longGrass, "long_grass", kLongGrass, sizeof(LongGrass) / kFloat, false, out->patchCount);
  out->waterMeshes = GardenMeshes(water, "water", kWater, sizeof(Water) / kFloat, false, out->waterCount);
  return out;
}

// The A* grid: its sides, cell size and nodes (the positions, the words at +12 and the flags from their accessors). A grid
// the installer kept no nodes for has none, as a 0 by 0 grid.
db::dbAStar_s* ModelBuilder::AStar(const json& object) {
  constexpr uint32_t kMaxNodes = 1u << 20;
  db::dbAStar_s* out = Make<db::dbAStar_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "astar");
  uint32_t width = 0;
  uint32_t height = 0;
  fields_.Read("width", width);
  fields_.Read("height", height);
  fields_.Read("cell", out->cell);
  const uint64_t count = uint64_t(width) * height;
  if (count == 0 || count > kMaxNodes) {
    return out;
  }
  const json* const positionsField = fields_.Need("positions");
  const json* const wordsField = fields_.Need("words");
  const json* const flagsField = fields_.Need("flags");
  const float* const positions = positionsField != nullptr ? FloatAccessor(*positionsField, "positions", 3, static_cast<uint32_t>(count)) : nullptr;
  uint32_t wordCount = 0;
  uint32_t flagCount = 0;
  const uint16_t* const words = wordsField != nullptr ? IndexAccessor(*wordsField, "words", &wordCount) : nullptr;
  const uint16_t* const flags = flagsField != nullptr ? IndexAccessor(*flagsField, "flags", &flagCount) : nullptr;
  if (positions == nullptr || words == nullptr || flags == nullptr || wordCount != count || flagCount != count) {
    fields_.Bad("astar", std::format("not {} nodes of positions, words and flags", count));
    return out;
  }
  db::dbAStarNode_s* const nodes = Make<db::dbAStarNode_s>(size_t(count));
  if (nodes == nullptr) {
    return out;
  }
  for (size_t i = 0; i < count; ++i) {
    nodes[i].position = {positions[i * 3], positions[i * 3 + 1], positions[i * 3 + 2]};
    nodes[i].unknown_0C = words[i];
    nodes[i].flags = flags[i];
  }
  out->width = static_cast<int32_t>(width);
  out->height = static_cast<int32_t>(height);
  out->nodes = nodes;
  return out;
}

// A list of the garden setup's meshes, the elements of each interleaved into vertices of vertexFloats floats. A mesh
// the install has without data keeps its place, empty: the texture sets go by it.
db::dbGardenMesh_s* ModelBuilder::GardenMeshes(const json& meshes, std::string_view list, std::span<const MeshElement> elements, size_t vertexFloats, bool textureSets, int32_t& count) {
  count = static_cast<int32_t>(meshes.size());
  db::dbGardenMesh_s* const out = meshes.empty() ? nullptr : Make<db::dbGardenMesh_s>(meshes.size());
  for (size_t i = 0; out != nullptr && i < meshes.size(); ++i) {
    db::dbGardenMesh_s& mesh = out[i];
    const std::string where = std::format("garden_setup {}[{}]", list, i);
    fields_.Begin(meshes[i], where);
    fields_.Read("min", mesh.min);
    fields_.Read("max", mesh.max);
    fields_.Read("vertex_count", mesh.numVertices);
    fields_.Read("index_count", mesh.numIndices);
    if (textureSets) {
      const std::string name = fields_.Text("texture_set");
      mesh.setName = name.empty() ? nullptr : MakeString(name);
    }
    if (mesh.numVertices <= 0 || mesh.numIndices <= 0) {
      continue;
    }
    if (const json* const indices = fields_.Need("indices")) {
      mesh.indices = LongIndexAccessor(*indices, "indices", static_cast<uint32_t>(mesh.numIndices));
    }
    const json* const attributes = fields_.Need("attributes");
    float* const vertices = Make<float>(size_t(mesh.numVertices) * vertexFloats);
    mesh.vertices = vertices;
    if (attributes == nullptr || vertices == nullptr) {
      continue;
    }
    fields_.Begin(*attributes, where + " attributes");
    for (const MeshElement& element : elements) {
      const json* const accessor = fields_.Need(element.name);
      const float* const numbers = accessor != nullptr ? FloatAccessor(*accessor, element.name, element.components, static_cast<uint32_t>(mesh.numVertices)) : nullptr;
      for (int32_t v = 0; numbers != nullptr && v < mesh.numVertices; ++v) {
        std::copy_n(numbers + size_t(v) * element.components, element.components, vertices + size_t(v) * vertexFloats + element.offset);
      }
    }
  }
  return out;
}

// The A* break connections: the count and its pairs of node indices (two 32 bit indices a pair). None for a count of 0.
db::dbAStarBreakConnection_s* ModelBuilder::AStarBreak(const json& object) {
  db::dbAStarBreakConnection_s* out = Make<db::dbAStarBreakConnection_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "astar_break");
  uint32_t count = 0;
  fields_.Read("count", count);
  if (count == 0) {
    return out;
  }
  const json* const pairsField = fields_.Need("pairs");
  const uint32_t* const indices = pairsField != nullptr ? LongIndexAccessor(*pairsField, "pairs", count * 2) : nullptr;
  if (indices == nullptr) {
    return out;
  }
  db::dbAStarNodePair_s* const pairs = Make<db::dbAStarNodePair_s>(size_t(count));
  if (pairs == nullptr) {
    return out;
  }
  for (uint32_t i = 0; i < count; ++i) {
    pairs[i] = {static_cast<int32_t>(indices[i * 2]), static_cast<int32_t>(indices[i * 2 + 1])};
  }
  out->count = static_cast<int32_t>(count);
  out->pairs = pairs;
  return out;
}

// The mould: its vertices (a position and the value it carries to the ground), its triangles with the layer of the ground
// each shapes, and its bounds.
db::dbMoldGeometry_s* ModelBuilder::Mould(const json& object) {
  db::dbMoldGeometry_s* out = Make<db::dbMoldGeometry_s>();
  if (out == nullptr) {
    return nullptr;
  }
  fields_.Begin(object, "mould");
  uint32_t vertexCount = 0;
  uint32_t triangleCount = 0;
  fields_.Read("vertex_count", vertexCount);
  fields_.Read("triangle_count", triangleCount);
  fields_.Read("min", out->boundA);
  fields_.Read("max", out->boundB);
  if (vertexCount == 0 || triangleCount == 0) {
    return out;
  }
  const json* const verticesField = fields_.Need("vertices");
  const json* const cornersField = fields_.Need("corners");
  const json* const layersField = fields_.Need("layers");
  float* const vertices = verticesField != nullptr ? FloatAccessor(*verticesField, "vertices", 4, vertexCount) : nullptr;
  const uint32_t* const corners = cornersField != nullptr ? LongIndexAccessor(*cornersField, "corners", triangleCount * 3) : nullptr;
  const uint32_t* const layers = layersField != nullptr ? LongIndexAccessor(*layersField, "layers", triangleCount) : nullptr;
  if (vertices == nullptr || corners == nullptr || layers == nullptr) {
    return out;
  }
  if (std::any_of(corners, corners + size_t(triangleCount) * 3, [vertexCount](uint32_t corner) { return corner >= vertexCount; })) {
    fields_.Bad("corners", "names a vertex there is not");
    return out;
  }
  db::dbMoldTriangle_s* const triangles = Make<db::dbMoldTriangle_s>(triangleCount);
  if (triangles == nullptr) {
    return out;
  }
  for (uint32_t i = 0; i < triangleCount; ++i) {
    std::copy_n(corners + size_t(i) * 3, 3, triangles[i].index);
    triangles[i].type = layers[i];
  }
  static_assert(sizeof(db::dbMoldVertex_s) == 4 * sizeof(float));
  out->vertices = reinterpret_cast<db::dbMoldVertex_s*>(vertices);
  out->vertexCount = vertexCount;
  out->triangles = triangles;
  out->count = triangleCount;
  return out;
}

// What the units of the triangle hits begin with (dbTriHitUnit_s.id), the kinds the converter names, and the bytes of a
// unit up to where the next one starts.
constexpr uint32_t kTriangleHitId = 4661;
constexpr std::string_view kHitCubes = "cubes";
constexpr std::string_view kHitJoint = "joint";

size_t HitUnitBytes(size_t bytes) {
  constexpr size_t kAlignment = alignof(db::dbTriHitBanjoCubes_s);
  static_assert(kAlignment == alignof(db::dbTriHitJoint_s) && kAlignment == alignof(db::dbTriHit_s) && sizeof(db::dbTriHit_s) % kAlignment == 0);
  return (bytes + kAlignment - 1) / kAlignment * kAlignment;
}

size_t HitCubesBytes(uint32_t cells) {
  return HitUnitBytes(offsetof(db::dbTriHitBanjoCubes_s, arrays) + size_t(cells) * sizeof(db::dbTriHitPrimArray_s));
}

// The triangle hits: a header with the positions, and the units after it in the same block, as the game walks them by
// their sizes.
db::dbTriHit_s* ModelBuilder::TriangleHits(const json& object) {
  constexpr uint32_t kMaxCells = 1u << 20;
  constexpr uint8_t kPositionType = 4;  // as every retail model has them; nothing reads it
  fields_.Begin(object, "triangle_hits");
  uint32_t positionCount = 0;
  fields_.Read("position_count", positionCount);
  const json& units = fields_.Array("units");
  std::vector<uint32_t> cells(units.size());  // a cubes unit's
  size_t bytes = sizeof(db::dbTriHit_s);
  for (size_t i = 0; i < units.size(); ++i) {
    fields_.Begin(units[i], std::format("triangle_hits units[{}]", i));
    const std::string type = fields_.Text("type");
    if (type == kHitCubes) {
      fields_.Read("cell_count", cells[i]);
    } else if (type != kHitJoint) {
      fields_.Bad("type", "not cubes or joint");
    }
    if (cells[i] > kMaxCells) {
      fields_.Bad("cell_count", "too many cells");
    }
    if (fields_.Failed()) {
      return nullptr;
    }
    bytes += type == kHitCubes ? HitCubesBytes(cells[i]) : HitUnitBytes(sizeof(db::dbTriHitJoint_s));
  }
  auto* const out = reinterpret_cast<db::dbTriHit_s*>(Make<uint64_t>((bytes + sizeof(uint64_t) - 1) / sizeof(uint64_t)));
  if (out == nullptr || positionCount == 0) {
    return out;
  }
  fields_.Begin(object, "triangle_hits");
  const json* const positionsField = fields_.Need("positions");
  float* const positions = positionsField != nullptr ? FloatAccessor(*positionsField, "positions", 3, positionCount) : nullptr;
  if (positions == nullptr) {
    return out;
  }
  static_assert(sizeof(ml::mlVec) == 3 * sizeof(float));
  out->posArray.type = kPositionType;
  out->posArray.stride = sizeof(ml::mlVec);
  out->posArray.numPositions = positionCount;
  out->posArray.positions = reinterpret_cast<ml::mlVec*>(positions);
  uint8_t* at = reinterpret_cast<uint8_t*>(out + 1);
  for (size_t i = 0; i < units.size(); ++i) {
    fields_.Begin(units[i], std::format("triangle_hits units[{}]", i));
    auto* const unit = reinterpret_cast<db::dbTriHitUnit_s*>(at);
    const bool cubes = fields_.Text("type") == kHitCubes;
    unit->type = cubes ? db::kTriHitTypeBanjoCubes : db::kTriHitTypeJoint;
    unit->size = static_cast<uint32_t>(cubes ? HitCubesBytes(cells[i]) : HitUnitBytes(sizeof(db::dbTriHitJoint_s)));
    unit->id = kTriangleHitId;
    fields_.Read("surface_mask", unit->surfaceMask);
    const bool made = cubes ? HitCubes(positionCount, cells[i], *reinterpret_cast<db::dbTriHitBanjoCubes_s*>(at)) : HitJoint(positionCount, *reinterpret_cast<db::dbTriHitJoint_s*>(at));
    if (!made) {
      return out;
    }
    at += unit->size;
    ++out->numUnits;
  }
  return out;
}

// The triangles of the unit the fields are at, in one list (null for none); false when something of them is missing or
// does not fit.
bool ModelBuilder::HitTriangles(uint32_t positions, uint32_t& count, db::dbTriHitPrim_s*& triangles) {
  triangles = nullptr;
  fields_.Read("triangle_count", count);
  if (count == 0) {
    return true;
  }
  const json* const cornersField = fields_.Need("corners");
  const json* const masksField = fields_.Need("surface_masks");
  const json* const groupsField = fields_.Need("groups");
  const json* const typesField = fields_.Need("surface_types");
  uint32_t groupCount = 0;
  uint32_t typeCount = 0;
  const uint32_t* const corners = cornersField != nullptr ? LongIndexAccessor(*cornersField, "corners", count * 3) : nullptr;
  const uint32_t* const masks = masksField != nullptr ? LongIndexAccessor(*masksField, "surface_masks", count) : nullptr;
  const uint16_t* const groups = groupsField != nullptr ? IndexAccessor(*groupsField, "groups", &groupCount) : nullptr;
  const uint16_t* const types = typesField != nullptr ? IndexAccessor(*typesField, "surface_types", &typeCount) : nullptr;
  if (corners == nullptr || masks == nullptr || groups == nullptr || types == nullptr || groupCount != count || typeCount != count) {
    fields_.Bad("triangle_count", std::format("not {} triangles of corners, surfaces, groups and types", count));
    return false;
  }
  if (std::any_of(corners, corners + size_t(count) * 3, [positions](uint32_t corner) { return corner >= positions; })) {
    fields_.Bad("corners", "names a position there is not");
    return false;
  }
  triangles = Make<db::dbTriHitPrim_s>(count);
  if (triangles == nullptr) {
    return false;
  }
  for (uint32_t i = 0; i < count; ++i) {
    db::dbTriHitPrim_s& triangle = triangles[i];
    std::copy_n(corners + size_t(i) * 3, 3, triangle.corner);
    triangle.surfaceMask = masks[i];
    triangle.group = static_cast<uint8_t>(groups[i]);
    triangle.surfaceType = static_cast<uint8_t>(types[i]);
  }
  return true;
}

// The rest of a cubes unit: its grid, and each cell's part of the one list of triangles.
bool ModelBuilder::HitCubes(uint32_t positions, uint32_t cells, db::dbTriHitBanjoCubes_s& out) {
  fields_.Read("low_cell", out.lowCell);
  fields_.Read("high_cell", out.highCell);
  fields_.Read("origin", out.origin);
  fields_.Read("row", out.rowStride);
  fields_.Read("layer", out.layerStride);
  fields_.Read("cell_size", out.cellSize);
  // The tests step from the lowest to the highest cell of each axis by the two strides: every step has to be a cell.
  const int64_t steps[3] = {int64_t(out.highCell[0]) - out.lowCell[0], int64_t(out.highCell[1]) - out.lowCell[1], int64_t(out.highCell[2]) - out.lowCell[2]};
  const bool ordered = steps[0] >= 0 && steps[1] >= 0 && steps[2] >= 0 && out.rowStride > 0 && out.layerStride > 0 && out.cellSize > 0;
  if (!ordered || steps[0] + steps[1] * out.rowStride + steps[2] * out.layerStride >= int64_t(cells)) {
    fields_.Bad("low_cell", std::format("its cells do not fit in the {} there are", cells));
    return false;
  }
  out.numArrays = cells;
  uint32_t count = 0;
  db::dbTriHitPrim_s* triangles = nullptr;
  const json* const perCellField = fields_.Need("triangles_per_cell");
  const uint32_t* const perCell = perCellField != nullptr ? LongIndexAccessor(*perCellField, "triangles_per_cell", cells) : nullptr;
  if (perCell == nullptr || !HitTriangles(positions, count, triangles)) {
    return false;
  }
  uint32_t first = 0;
  for (uint32_t cell = 0; cell < cells; ++cell) {
    if (perCell[cell] > count - first) {
      fields_.Bad("triangles_per_cell", std::format("more than the {} triangles there are", count));
      return false;
    }
    out.arrays[cell].count = perCell[cell];
    out.arrays[cell].prims = perCell[cell] != 0 ? triangles + first : nullptr;
    first += perCell[cell];
  }
  return true;
}

// The rest of a joint unit: its triangles and the joint they move with.
bool ModelBuilder::HitJoint(uint32_t positions, db::dbTriHitJoint_s& out) {
  fields_.Read("joint", out.joint);
  db::dbTriHitPrim_s* triangles = nullptr;
  if (!HitTriangles(positions, out.prims.count, triangles)) {
    return false;
  }
  out.prims.prims = triangles;
  return true;
}

// A unit's record from its object, by its kind's field; null for a unit the converter lists without converting.
void* ModelBuilder::Unit(int32_t id, const json& unit) {
  if (!unit.value("converted", false)) {
    return nullptr;
  }
  fields_.Begin(unit, std::format("units (id {})", id));
  switch (id) {
    case db::kUnitTypeLocators: if (const json* v = fields_.Need("locators")) return Locators(*v); break;
    case db::kUnitTypeVolumeList: if (const json* v = fields_.Need("volumes")) return Volumes(*v); break;
    case db::kUnitTypeExtent: if (const json* v = fields_.Need("extent")) return Extent(*v); break;
    case db::kUnitTypeJointMap: if (const json* v = fields_.Need("joint_map")) return JointMap(*v); break;
    case db::kUnitTypeSwitches: if (const json* v = fields_.Need("switches")) return Switches(*v); break;
    case db::kUnitTypeLightVolumes: if (const json* v = fields_.Need("lights")) return Lights(*v); break;
    case db::kUnitTypeGardenSetup: if (const json* v = fields_.Need("garden_setup")) return GardenSetup(*v); break;
    case db::kUnitTypeVertexPath: if (const json* v = fields_.Need("vertex_path")) return VertexPath(*v); break;
    case db::kUnitTypeAStar: if (const json* v = fields_.Need("astar")) return AStar(*v); break;
    case db::kUnitTypeMold: if (const json* v = fields_.Need("mould")) return Mould(*v); break;
    case db::kUnitTypeTriHits: if (const json* v = fields_.Need("triangle_hits")) return TriangleHits(*v); break;
    case db::kUnitTypeAStarBreak: if (const json* v = fields_.Need("astar_break")) return AStarBreak(*v); break;
    default: fields_.Bad("converted", "a unit kind this program does not know: the file is from a newer installer and needs a newer program"); break;
  }
  return nullptr;
}

bool ModelBuilder::Build(db::dbModel_s& model, std::string* problem) {
  const json* ext = nullptr;
  if (const auto extensions = glb_.document.find("extensions"); extensions != glb_.document.end() && extensions->is_object()) {
    if (const auto found = extensions->find(kExtension); found != extensions->end() && found->is_object()) {
      ext = &*found;
    }
  }
  if (ext == nullptr) {
    *problem = std::format("the glb has no {} extension", kExtension);
    return false;
  }
  const uint32_t version = ext->value("version", 0u);
  if (version != kModelExtensionVersion) {
    *problem = std::format("the glb's {} is version {} and this loader reads version {}: the install predates the model converter that writes it (install again)", kExtension, version, kModelExtensionVersion);
    return false;
  }
  fields_.Begin(*ext, "the model");
  fields_.Read("model_flags", model.flags);

  // The units in the glb's order: the scene graph from the extension's own fields, the others from their objects.
  const json& units = fields_.Array("units");
  std::vector<db::dbModelUnit_s> made;
  for (size_t i = 0; i < units.size(); ++i) {
    fields_.Begin(units[i], std::format("units[{}]", i));
    int32_t id = -1;
    fields_.Read("id", id);
    void* record = id == db::kUnitTypeScenegraph ? static_cast<void*>(Scenegraph(*ext)) : Unit(id, units[i]);
    if (outOfMemory_) {
      *problem = "out of memory";
      return false;
    }
    if (record != nullptr) {
      made.push_back({id, record});
    }
  }
  if (!fields_.Clean(problem)) {
    return false;
  }
  db::dbModelUnit_s* table = Make<db::dbModelUnit_s>(made.size());
  if (table == nullptr) {
    *problem = "out of memory";
    return false;
  }
  std::copy(made.begin(), made.end(), table);
  model.units = table;
  model.numUnits = static_cast<uint32_t>(made.size());
  return true;
}

}  // namespace

bool LoadModelGlb(std::span<const uint8_t> bytes, const LoadRequest& request, Loaded& out, std::string* problem) {
  Glb glb;
  if (!ParseGlb(bytes, glb, problem)) {
    return false;
  }
  ModelOwner* owner = static_cast<ModelOwner*>(AllocateCleared(sizeof(ModelOwner), kAlignmentOf<ModelOwner>));
  if (owner == nullptr) {
    *problem = "out of memory";
    return false;
  }
  owner->blocks = new ModelBlocks();
  ModelBuilder builder(glb, request, *owner->blocks);
  if (!builder.Build(owner->model, problem)) {
    Release(owner);
    return false;
  }
  out.kind = kKindModel;
  out.data = &owner->model;
  out.dataSize = static_cast<uint32_t>(std::min<uint64_t>(owner->blocks->bytes + sizeof(ModelOwner), UINT32_MAX));
  out.gpuSize = 0;  // the renderer's buffers are made from the CPU records, outside the asset system's count
  out.release = Release;
  return true;
}

bool LoadModel(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  return LoadModelGlb(content.Bytes(), request, out, problem);
}

extern const Loader kLoaderModel;
const Loader kLoaderModel{
    .type = "model",
    .load = LoadModel,
};

}  // namespace detip::native::assets
