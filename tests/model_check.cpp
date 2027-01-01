// model_check: the installed models and accessory models, as the model loader gives them to the game (db::dbModel_s
// and its units, game/db/db_types.h; the scene graph and its nodes, game/scenegraph/scenegraph_types.h), against what
// stage 1 reads from the game's own pack (docs/native_install.md 10.4, Model; the converter is
// install/models.cpp, the loader assets/loaders/model.cpp).
//
// Stage 1 reads an open model asset as the dbModel_s at the start of its .data (big endian, its pointers relocated):
// the unit table and each unit by offset, the scene graph's draw nodes by walking child and sibling words from the
// root, their vertex and index data in the .gpu block. For every model of the install's index.csv this reads the asset
// from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, the way stage 1's
// readers read it (the offsets are the console's: docs/re/models.md 8, docs/re/scenegraph.md, the converter's), loads
// the model through the loader, and compares the values, field by field (floats by their bits):
//
// * the units: every unit the converter installs (0 the scene graph, 2 the locators, 4 the volumes, 5 the extent, 6 the
//   triangle hits, 8 the joint map, 17 the light volumes, 19 the mould, 21 the vertex path, 24 the switches) is in the record with its type; the others are
//   counted as not installed yet;
// * the scene graph: its counts, constant tables, technique, slot and colour displacement names, blend shape units, bit
//   units, buffer table sizes, flags and fur constraint; its texture unit (a shared texture by its name, one of the
//   model's own by its size); the cull tree node by node; the draw nodes walked together with the record's tree, each
//   node's header and its type's fields, every index of every index list, and every component of every float element
//   (format 32_32_32_FLOAT, the positions and their kind) of every vertex;
// * the other units field by field, the volumes walked by their size as the console walks them; the vertex path node
//   by node, each link (a pointer in the pack, a pointer into the record's node list natively) by the node it reaches.
//
// The model extras (modelextras: models with no scene graph, the garden backgrounds' vertex paths) are checked as models.
//
// Each glb's glTF materials, which only model viewers read, are checked against the draws the game makes
// (model_check_materials.h): the textures of each role by slot, each embedded image the same pixels as its installed
// DDS's top level, the UV sets value for value, the alpha and the sides. The material table is the renderer's (DETIP_MODEL_MATERIALS, data/materials).
//
// Usage: model_check <game folder holding Beta> <install content folder> [--convert] [--every <n>] [--only <text>]
// [--vertex-paths] [--write <folder>]. --vertex-paths checks only the models and model extras that have a vertex path (ctest's
// vertexpath_check).
// --convert converts each model from the pack with the installer's model converter in memory and loads that glb, so
// the loader and its converter can be checked before an install is made again; --write also writes each glb it converted
// into the folder under its name in an install, to run the game with; --every checks every n-th model, --only
// the models whose name holds the text. Exits 0 when everything matches, 1 when anything differs, 77 (skipped, for
// ctest) when the game folder or the install has no models.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/model_loader.h"
#include "game/db/db_types.h"
#include "game/render/render_device.h"
#include "game/scenegraph/scenegraph_types.h"
#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/models.h"
#include "tests/model_check_materials.h"
#include "tests/pack_reader.h"

// The build gives the material table's full path (tests/CMakeLists.txt); a compile on its own, such as
// tools/detip/native_check.ps1's, finds it from the repository's root.
#ifndef DETIP_MODEL_MATERIALS
#define DETIP_MODEL_MATERIALS "data/materials/model_materials.bin"
#endif

namespace {

namespace fs = std::filesystem;
namespace install = detip::install;
namespace native = detip::native;
namespace db = native::db;
namespace sg = native::scenegraph;
using detip::tests::Failures;
using install::AssetReader;
using native::Ptr;
namespace ml = native::ml;

// The units the converter installs.
constexpr int32_t kInstalledUnits[] = {db::kUnitTypeScenegraph, db::kUnitTypeLocators, db::kUnitTypeVolumeList, db::kUnitTypeExtent, db::kUnitTypeJointMap, db::kUnitTypeTriHits, db::kUnitTypeAStar, db::kUnitTypeGardenSetup, db::kUnitTypeLightVolumes, db::kUnitTypeMold, db::kUnitTypeVertexPath, db::kUnitTypeSwitches};

// The asset types checked: models, accessories and models' extras.
bool IsModelType(const std::string& type) { return type == "model" || type == "accessorymodel" || type == "modelextras"; }

// Whether the pack's model has a unit of the type.
bool HasUnit(const AssetReader& r, int32_t id) {
  const std::optional<uint32_t> table = r.DataPointer(0);
  for (uint32_t i = 0; table && i < r.U32(4); ++i) {
    if (r.I32(*table + i * 8) == id) {
      return true;
    }
  }
  return false;
}

// One model's comparison: the pack's asset read as stage 1 reads it, the record the loader gave.
class ModelCheck {
 public:
  ModelCheck(const install::Caff& caff, std::string name, Failures& failures) : caff_(caff), r_(caff, 0), name_(std::move(name)), failures_(failures) {}

  void Run(const db::dbModel_s& model);
  uint64_t Values() const { return values_; }
  uint64_t Nodes() const { return nodes_; }
  uint64_t Indices() const { return indices_; }
  uint64_t Vertices() const { return vertexValues_; }
  uint64_t PathNodes() const { return pathNodes_; }
  uint64_t PathLinks() const { return pathLinks_; }
  const std::unordered_map<int32_t, uint32_t>& UnitsLeft() const { return left_; }

 private:
  template <typename A, typename B>
  void Same(const std::string& what, A pack, B record) {
    ++values_;
    if (static_cast<int64_t>(pack) != static_cast<int64_t>(record)) {
      failures_.Fail("%s %s: pack %lld, record %lld", name_.c_str(), what.c_str(), static_cast<long long>(pack), static_cast<long long>(record));
    }
  }
  void SameFloat(const std::string& what, float pack, float record) {
    ++values_;
    if (std::bit_cast<uint32_t>(pack) != std::bit_cast<uint32_t>(record)) {
      failures_.Fail("%s %s: pack %.9g, record %.9g", name_.c_str(), what.c_str(), pack, record);
    }
  }
  void SameFloats(const std::string& what, uint32_t at, const float* record, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
      SameFloat(what + "[" + std::to_string(i) + "]", r_.F32(at + i * 4), record[i]);
    }
  }
  void SameVec(const std::string& what, uint32_t at, const ml::mlVec& record) {
    const float values[3] = {record.x, record.y, record.z};
    SameFloats(what, at, values, 3);
  }
  void SameText(const std::string& what, const std::string& pack, const char* record) {
    ++values_;
    const std::string have = record != nullptr ? record : "";
    if (pack != have) {
      failures_.Fail("%s %s: pack \"%s\", record \"%s\"", name_.c_str(), what.c_str(), pack.c_str(), have.c_str());
    }
  }
  void Fail(const std::string& what) { failures_.Fail("%s %s", name_.c_str(), what.c_str()); }

  // A pointer slot's target bytes in its section (empty for a null pointer).
  std::span<const uint8_t> TargetBytes(uint32_t slot) const {
    const std::optional<AssetReader::Target> target = r_.Pointer(slot);
    if (!target) {
      return {};
    }
    const std::span<const uint8_t> section = r_.Section(target->section);
    return target->offset <= section.size() ? section.subspan(target->offset) : std::span<const uint8_t>();
  }

  // A table of name pointers in the pack against the record's names.
  void Names(const std::string& what, uint32_t tableSlot, uint32_t count, const Ptr<Ptr<char>>& names, int32_t recordCount) {
    Same(what + " count", count, recordCount);
    const std::optional<uint32_t> table = r_.DataPointer(tableSlot);
    for (uint32_t i = 0; table && i < count && i < static_cast<uint32_t>(recordCount); ++i) {
      SameText(what + "[" + std::to_string(i) + "]", r_.StringAt(*table + i * 4), names[i]);
    }
  }

  void Scenegraph(uint32_t at, const sg::dbScenegraph_s& record);
  void TextureUnit(const std::string& what, uint32_t at, const sg::dbModelTextureUnit_s& unit);
  void Node(uint32_t at, const sg::ndGroup_s* node, const std::string& where);
  void VertexBuffer(uint32_t at, const sg::ndVertexBuffer_s& node, const std::string& where);
  void Geometry(uint32_t at, const sg::ndGeometry_s& node, const std::string& where);
  void IndexList(const std::string& what, uint32_t slot, uint32_t count, const uint16_t* record);
  void CullNode(uint32_t at, const sg::ndVisGroup_s* node, const std::string& where);
  void Locators(uint32_t at, const db::dbLocator_s& record);
  void Volumes(uint32_t at, const db::dbModelVolumeList_s& record);
  void Extent(uint32_t at, const db::dbExtent_s& record);
  void JointMap(uint32_t at, uint32_t bytes, const db::dbJointMap_s& record);
  void Switches(uint32_t at, const db::dbModelSwitches_s& record);
  void Lights(uint32_t at, const db::dbLightVolumes_s& record);
  void VertexPath(uint32_t at, const db::dbVertexPath_s& record);
  void GardenSetup(uint32_t at, const db::dbGardenSetup_s& record);
  void AStar(uint32_t at, const db::dbAStar_s& record);
  void TriangleHits(uint32_t at, const db::dbTriHit_s& record);
  void TriangleHitList(const std::string& what, uint32_t entry, const db::dbTriHitPrimArray_s& triangles);
  void Mould(uint32_t at, const db::dbMoldGeometry_s& record);
  void GardenMeshes(const std::string& what, uint32_t list, uint32_t recordBytes, uint32_t stride, uint32_t indexBytes, const db::dbGardenMesh_s* meshes, int32_t count, size_t vertexFloats);
  void NodeLink(const std::string& what, uint32_t slot, uint32_t nodes, const db::dbVertexPath_s& record, const db::dbVertexPathNode_s* link);
  void IndexList(const std::string& what, uint32_t at, const Ptr<int32_t>& list, int32_t count);

  const install::Caff& caff_;
  AssetReader r_;
  std::string name_;
  Failures& failures_;
  uint64_t values_ = 0;
  uint64_t nodes_ = 0;
  uint64_t indices_ = 0;
  uint64_t vertexValues_ = 0;
  uint64_t pathNodes_ = 0;
  uint64_t pathLinks_ = 0;
  std::unordered_map<int32_t, uint32_t> left_;
};

void ModelCheck::Run(const db::dbModel_s& model) {
  Same("model flags", r_.U32(8), model.flags);
  const std::optional<uint32_t> table = r_.DataPointer(0);
  const uint32_t count = r_.U32(4);
  // Each unit's bytes run to the next unit or the unit table (for the joint map's length).
  std::vector<uint32_t> starts;
  for (uint32_t i = 0; table && i < count; ++i) {
    if (const std::optional<uint32_t> at = r_.DataPointer(*table + i * 8 + 4)) starts.push_back(*at);
  }
  if (table) starts.push_back(*table);
  std::sort(starts.begin(), starts.end());
  uint32_t installed = 0;
  for (uint32_t i = 0; table && i < count; ++i) {
    const int32_t id = r_.I32(*table + i * 8);
    const std::optional<uint32_t> at = r_.DataPointer(*table + i * 8 + 4);
    if (std::find(std::begin(kInstalledUnits), std::end(kInstalledUnits), id) == std::end(kInstalledUnits) || !at) {
      ++left_[id];
      continue;
    }
    ++installed;
    const void* unit = nullptr;
    for (uint32_t u = 0; u < model.numUnits; ++u) {
      if (model.units[u].type == id) {
        unit = model.units[u].unit;
        break;
      }
    }
    if (unit == nullptr) {
      Fail("unit " + std::to_string(id) + " is not in the record");
      continue;
    }
    const auto next = std::upper_bound(starts.begin(), starts.end(), *at);
    const uint32_t bytes = next != starts.end() ? *next - *at : 0;
    switch (id) {
      case db::kUnitTypeScenegraph: Scenegraph(*at, *static_cast<const sg::dbScenegraph_s*>(unit)); break;
      case db::kUnitTypeLocators: Locators(*at, *static_cast<const db::dbLocator_s*>(unit)); break;
      case db::kUnitTypeVolumeList: Volumes(*at, *static_cast<const db::dbModelVolumeList_s*>(unit)); break;
      case db::kUnitTypeExtent: Extent(*at, *static_cast<const db::dbExtent_s*>(unit)); break;
      case db::kUnitTypeJointMap: JointMap(*at, bytes, *static_cast<const db::dbJointMap_s*>(unit)); break;
      case db::kUnitTypeSwitches: Switches(*at, *static_cast<const db::dbModelSwitches_s*>(unit)); break;
      case db::kUnitTypeLightVolumes: Lights(*at, *static_cast<const db::dbLightVolumes_s*>(unit)); break;
      case db::kUnitTypeVertexPath: VertexPath(*at, *static_cast<const db::dbVertexPath_s*>(unit)); break;
      case db::kUnitTypeGardenSetup: GardenSetup(*at, *static_cast<const db::dbGardenSetup_s*>(unit)); break;
      case db::kUnitTypeMold: Mould(*at, *static_cast<const db::dbMoldGeometry_s*>(unit)); break;
      case db::kUnitTypeTriHits: TriangleHits(*at, *static_cast<const db::dbTriHit_s*>(unit)); break;
      case db::kUnitTypeAStar: AStar(*at, *static_cast<const db::dbAStar_s*>(unit)); break;
      default: break;
    }
  }
  Same("installed units", installed, model.numUnits);
}

// A texture unit: a shared texture by its name, one of the model's own by its size (its dbTexture's width and height
// at +8 and +10 of the inner asset's .data).
void ModelCheck::TextureUnit(const std::string& what, uint32_t at, const sg::dbModelTextureUnit_s& unit) {
  const uint32_t count = r_.U32(at);
  Same(what + " count", count, unit.numTextures);
  const std::optional<uint32_t> headers = r_.DataPointer(at + 4);
  const std::optional<uint32_t> aids = r_.DataPointer(at + 8);
  for (uint32_t i = 0; i < count && i < unit.numTextures; ++i) {
    const std::string where = what + "[" + std::to_string(i) + "]";
    const std::string shared = aids ? r_.StringAt(*aids + i * 4) : std::string();
    if (!shared.empty()) {
      SameText(where + " name", shared, reinterpret_cast<const char*>(unit.textureAssetId[i].get()));
      continue;
    }
    const std::optional<AssetReader::Target> header = headers ? r_.Pointer(*headers + i * 4) : std::nullopt;
    const db::dbTexture_s* texture = unit.textureHeaders[i];
    if (!header || texture == nullptr) {
      Fail(where + ": no texture of the model's own in " + (header ? "the record" : "the pack"));
      continue;
    }
    const install::CaffAsset& inner = caff_.assets[caff_.sections[header->section - 1].asset];
    Same(where + " width", install::LoadBigU16(inner.data.data() + 8), texture->width);
    Same(where + " height", install::LoadBigU16(inner.data.data() + 10), texture->height);
  }
}

void ModelCheck::Scenegraph(uint32_t s, const sg::dbScenegraph_s& record) {
  TextureUnit("textures", s + 8, record.textureList);
  Names("texture slot names", s + 20, r_.U32(s + 24), record.textureMapping, record.textureMappingSize);
  Same("numJoints", r_.I32(s + 28), record.numJoints);
  const uint32_t blendUnits = r_.U32(s + 36);
  Same("blend shape units", blendUnits, record.blendShapeListSize);
  const std::optional<uint32_t> blendList = r_.DataPointer(s + 32);
  for (uint32_t u = 0; blendList && u < blendUnits && u < static_cast<uint32_t>(record.blendShapeListSize); ++u) {
    const uint32_t e = *blendList + u * 12;
    // Each target's word (+4 points at them), 0 in every model and in the record.
    const std::optional<uint32_t> words = r_.DataPointer(e + 4);
    for (uint32_t t = 0; words && t < r_.U32(e + 8) && t < static_cast<uint32_t>(record.blendShapeList[u].numTargets); ++t) {
      Same("blend shape unit " + std::to_string(u) + " target word " + std::to_string(t), r_.U32(*words + t * 4), record.blendShapeList[u].targetWords[t]);
    }
    Names("blend shape unit " + std::to_string(u) + " targets", e, r_.U32(e + 8), record.blendShapeList[u].targetNames, record.blendShapeList[u].numTargets);
  }
  const auto constants = [&](const std::string& what, uint32_t listSlot, uint32_t count, const Ptr<sg::dbCustomShaderConst_s>& list, int32_t recordCount) {
    Same(what + " count", count, recordCount);
    const std::optional<uint32_t> table = r_.DataPointer(listSlot);
    for (uint32_t i = 0; table && i < count && i < static_cast<uint32_t>(recordCount); ++i) {
      const uint32_t e = *table + i * 44;
      const std::string name = r_.String(e).substr(0, 32);
      SameText(what + "[" + std::to_string(i) + "] name", name, list[i].name);
      Same(what + "[" + std::to_string(i) + "] count", r_.U32(e + 32), list[i].count);
      Same(what + "[" + std::to_string(i) + "] register", r_.I32(e + 36), list[i].reg);
    }
  };
  constants("vertex constants", s + 40, r_.U32(s + 44), record.customVsConstList, record.customVsConstListSize);
  Same("vsConstBase", r_.I32(s + 48), record.vsConstBase);
  constants("pixel constants", s + 52, r_.U32(s + 56), record.customPsConstList, record.customPsConstListSize);
  Same("psConstBase", r_.I32(s + 60), record.psConstBase);
  Names("techniques", s + 64, r_.U32(s + 68), record.shaderContextMapping, record.shaderContextMappingSize);
  Same("visArraySize", r_.I32(s + 72), record.visArraySize);
  Names("colour displacements", s + 76, r_.U32(s + 80), record.colourDisplacementNameMapping, record.colourDisplacementNameMappingSize);
  const uint32_t bits = r_.U32(s + 88);
  Same("bit units", bits, record.bitUnitListSize);
  const std::optional<uint32_t> bitList = r_.DataPointer(s + 84);
  for (uint32_t i = 0; bitList && i < bits && i < static_cast<uint32_t>(record.bitUnitListSize); ++i) {
    const uint32_t e = *bitList + i * 72;
    const sg::dbBitUnit_s& bit = record.bitUnitList[i];
    const std::string where = "bit " + std::to_string(i);
    Same(where + " originalJoint", r_.I32(e), bit.originalJoint);
    Same(where + " mappedJoint", r_.I32(e + 4), bit.mappedJoint);
    SameVec(where + " position", e + 8, bit.position);
    SameVec(where + " pivot", e + 20, bit.pivot);
    SameVec(where + " boxMin", e + 0x20, bit.boxMin);
    SameVec(where + " boxMax", e + 0x2C, bit.boxMax);
    SameText(where + " identifier", r_.StringAt(e + 0x38), bit.identifier);
    for (uint32_t w = 0; w < 3; ++w) Same(where + " tail", r_.U32(e + 0x3C + w * 4), bit.unknown_3C[w]);
  }
  Same("numExtendedJoints", r_.I32(s + 92), record.numExtendedJoints);
  Same("vertexBufferListSize", r_.I32(s + 100), record.vertexBufferListSize);
  Same("indexBufferListSize", r_.I32(s + 108), record.indexBufferListSize);
  Same("vertexDeclarationListSize", r_.I32(s + 116), record.vertexDeclarationListSize);
  Same("maxNumBlendShapeInfluences", r_.I32(s + 136), record.maxNumBlendShapeInfluences);
  Same("flags", r_.U32(s + 140), record.flags);
  SameFloat("furPhysicsSphereConstraintOffset", r_.F32(s + 144), record.furPhysicsSphereConstraintOffset);
  SameFloat("furPhysicsSphereConstraintRadius", r_.F32(s + 148), record.furPhysicsSphereConstraintRadius);
  if (r_.U32(s + 128) != 0) {
    ++left_[-1];  // membranes, not installed yet
  }
  if (const std::optional<uint32_t> root = r_.DataPointer(s)) {
    Node(*root, record.sgRoot, "node");
  } else if (record.sgRoot != nullptr) {
    Fail("a root node the pack does not have");
  }
  if (const std::optional<uint32_t> vis = r_.DataPointer(s + 4)) {
    CullNode(*vis, record.visRoot, "cull");
  } else if (record.visRoot != nullptr) {
    Fail("a cull tree the pack does not have");
  }
}

// A draw node and its subtree, the pack's child and sibling words walked together with the record's.
void ModelCheck::Node(uint32_t at, const sg::ndGroup_s* node, const std::string& where) {
  if (node == nullptr) {
    Fail(where + ": the record has no node here");
    return;
  }
  ++nodes_;
  const uint8_t type = r_.U8(at);
  Same(where + " type", type, node->type);
  Same(where + " passMask", r_.U8(at + 1), node->passMask);
  Same(where + " id", r_.U16(at + 2), node->id);
  const std::string here = where + " (id " + std::to_string(node->id) + ")";
  if (type != node->type) {
    return;
  }
  switch (type) {
    case sg::kNodeVertexShader: {
      const auto& vs = *reinterpret_cast<const sg::ndVertexShader_s*>(node);
      Same(here + " texcoord sets", r_.U8(at + 17), vs.numTexcoordSets);
      Same(here + " skinning", r_.U8(at + 18), vs.numSkinningInfluences);
      Same(here + " blend shapes", r_.U8(at + 19), vs.numBlendShapes);
      Same(here + " flags", r_.U16(at + 20), vs.flags);
      const uint32_t count = r_.U32(at + 24);
      Same(here + " techniques", count, vs.numTechniques);
      const std::optional<uint32_t> table = r_.DataPointer(at + 28);
      for (uint32_t t = 0; table && t < count && t < vs.numTechniques; ++t) {
        Same(here + " technique " + std::to_string(t) + " has a shader", r_.DataPointer(*table + t * 8).has_value(), vs.techniques[t].hash != 0);
      }
      break;
    }
    case sg::kNodeVertexBuffer: VertexBuffer(at, *reinterpret_cast<const sg::ndVertexBuffer_s*>(node), here); break;
    case sg::kNodePixelShader: {
      const auto& ps = *reinterpret_cast<const sg::ndPixelShader_s*>(node);
      Same(here + " flags", r_.U16(at + 16), ps.flags);
      const uint32_t count = r_.U16(at + 18);
      Same(here + " techniques", count, ps.numTechniques);
      const std::optional<uint32_t> table = r_.DataPointer(at + 20);
      for (uint32_t t = 0; table && t < count && t < ps.numTechniques; ++t) {
        Same(here + " technique " + std::to_string(t) + " has a shader", r_.DataPointer(*table + t * 8).has_value(), ps.techniques[t] != 0);
      }
      break;
    }
    case sg::kNodeShaderParams: {
      const auto& p = *reinterpret_cast<const sg::ndShaderParams_s*>(node);
      Same(here + " grayScaleSolidCutoff", r_.U8(at + 16), p.grayScaleSolidCutoff);
      Same(here + " numLayers", r_.U8(at + 17), p.numLayers);
      Same(here + " flags", r_.U16(at + 18), p.flags);
      Same(here + " psConstReg_Offset", r_.U8(at + 20), p.psConstReg_Offset);
      Same(here + " psConstReg_Gain", r_.U8(at + 21), p.psConstReg_Gain);
      Same(here + " psConstReg_VelvetGain", r_.U8(at + 22), p.psConstReg_VelvetGain);
      Same(here + " colourDisplacementSize", r_.U8(at + 23), p.colourDisplacementSize);
      SameFloat(here + " parallaxScale", r_.F32(at + 24), p.parallaxScale);
      SameFloat(here + " parallaxBias", r_.F32(at + 28), p.parallaxBias);
      Same(here + " alphaToCoverageMode", r_.U8(at + 32), p.alphaToCoverageMode);
      Same(here + " numUniqueUVSets", r_.U8(at + 33), p.numUniqueUVSets);
      Same(here + " perturbationScale", r_.U16(at + 34), p.perturbationScale);
      if (const std::optional<uint32_t> layers = r_.DataPointer(at + 36)) {
        for (uint32_t i = 0; i < p.numLayers; ++i) {
          Same(here + " layer texture", r_.U16(*layers + i * 4), p.layer[i].texture);
          Same(here + " layer flags", r_.U16(*layers + i * 4 + 2), p.layer[i].flags);
        }
      }
      if (const std::optional<uint32_t> rows = r_.DataPointer(at + 40)) {
        for (uint32_t i = 0; i < p.colourDisplacementSize; ++i) SameFloats(here + " colour displacement", *rows + i * 36, &p.colourDisplacement[i].offset.x, 9);
      }
      if (const std::optional<uint32_t> uv = r_.DataPointer(at + 44)) {
        for (uint32_t i = 0; i < p.numUniqueUVSets; ++i) {
          const uint32_t e = *uv + i * 24;
          const sg::ndShaderParamsUvAnimation_s& a = p.uniqueUVSetList[i];
          const float values[5] = {a.scrollU, a.scrollV, a.rotation, a.a, a.b};
          SameFloats(here + " uv animation", e, values, 5);
          Same(here + " uv animation register", r_.U32(e + 20), a.reg);
        }
      }
      break;
    }
    case sg::kNodeRigidIndex: {
      const auto& ri = *reinterpret_cast<const sg::ndRigidIndex_s*>(node);
      Same(here + " joints", r_.U16(at + 16), ri.numJoints);
      if (const std::optional<uint32_t> joints = r_.DataPointer(at + 20)) {
        for (uint32_t i = 0; i < ri.numJoints; ++i) Same(here + " joint", r_.U16(*joints + i * 2), ri.joints[i]);
      }
      break;
    }
    case sg::kNodeGeometry: Geometry(at, *reinterpret_cast<const sg::ndGeometry_s*>(node), here); break;
    case sg::kNodeFurGeometry: {
      const auto& fur = *reinterpret_cast<const sg::ndFurGeometry_s*>(node);
      Geometry(at, fur.geometry, here);
      Same(here + " baseTexture", r_.U16(at + 228), fur.baseTexture);
      Same(here + " shellNormalTexture", r_.U8(at + 230), fur.shellNormalTexture);
      Same(here + " shellTexture", r_.U8(at + 231), fur.shellTexture);
      SameFloat(here + " hairLength", r_.F32(at + 232), fur.hairLength);
      Same(here + " furFlags", r_.U32(at + 236), fur.furFlags);
      break;
    }
    default: break;
  }
  // The children in sibling order.
  const sg::ndGroup_s* child = node->child;
  uint32_t k = 0;
  for (std::optional<uint32_t> c = r_.DataPointer(at + 4); c; c = r_.DataPointer(*c + 8), ++k) {
    if (child == nullptr) {
      Fail(here + ": the record has fewer children");
      return;
    }
    Node(*c, child, where + "." + std::to_string(k));
    child = child->sibling;
  }
  if (child != nullptr) {
    Fail(here + ": the record has more children");
  }
}

void ModelCheck::VertexBuffer(uint32_t at, const sg::ndVertexBuffer_s& node, const std::string& here) {
  Same(here + " isDynamic", r_.U8(at + 16), node.isDynamic);
  const uint32_t streams = r_.U8(at + 17);
  Same(here + " numStreamLists", streams, node.numStreamLists);
  Same(here + " blendShapeIndex", r_.U8(at + 18), node.blendShapeIndex);
  Same(here + " numBlendShapeInfluences", r_.U8(at + 19), node.numBlendShapeInfluences);
  SameFloat(here + " blendShapeScale", r_.F32(at + 20), node.blendShapeScale);
  // A blending node has a target for every stream after the first (stream 1 + t is target t of its unit), however few
  // of them its influences draw at once.
  if (node.numBlendShapeInfluences != 0 && node.blendShapeIndex != sg::kNoBlendShapeUnit && streams > 1) {
    Same(here + " blend shape targets", streams - 1, node.numTargets);
    for (uint32_t t = 0; t < node.numTargets && node.targets != nullptr; ++t) {
      Same(here + " blend shape target stream", t + 1, node.targets[t].stream);
    }
  }
  const int32_t vertices = r_.I32(at + 24);
  Same(here + " numVerticesPerStream", vertices, node.numVerticesPerStream);
  const std::optional<uint32_t> table = r_.DataPointer(at + 28);
  for (uint32_t i = 0; table && i < streams && i < node.numStreamLists; ++i) {
    Same(here + " stream size", r_.U32(*table + i * 12 + 4), node.streamLists[i].size);
    Same(here + " stream stride", r_.U16(*table + i * 12 + 8), node.streamLists[i].stride);
  }
  if (!table || streams == 0 || node.vertices == nullptr) {
    return;
  }
  // Every 32_32_32_FLOAT element of every vertex, as stored (big endian floats at its offset in stream 0).
  const std::span<const uint8_t> data = TargetBytes(*table);
  const uint32_t stride = r_.U16(*table + 8);
  const uint32_t floats = node.vertexStride / 4;
  for (uint32_t e = 0; e < node.numElements; ++e) {
    const sg::ndVertexElement_s& element = node.elements[e];
    if (element.format != 57) {
      continue;
    }
    for (int32_t v = 0; v < vertices; ++v) {
      const uint64_t offset = uint64_t(v) * stride + element.offsetDwords * 4;
      if (offset + 12 > data.size()) {
        Fail(here + ": a vertex runs past its stream");
        return;
      }
      for (uint32_t c = 0; c < 3; ++c) {
        ++vertexValues_;
        const float pack = install::LoadBigF32(data.data() + offset + c * 4);
        const float record = node.vertices[size_t(v) * floats + element.offsetFloats + c];
        if (std::bit_cast<uint32_t>(pack) != std::bit_cast<uint32_t>(record)) {
          failures_.Fail("%s %s vertex %d element %u component %u: pack %.9g, record %.9g", name_.c_str(), here.c_str(), v, e, c, pack, record);
        }
      }
    }
  }
}

void ModelCheck::IndexList(const std::string& what, uint32_t slot, uint32_t count, const uint16_t* record) {
  const std::span<const uint8_t> data = TargetBytes(slot);
  if (count != 0 && (record == nullptr || data.size() < count * 2u)) {
    Fail(what + ": " + (record == nullptr ? "the record has no list" : "the pack's list runs past its section"));
    return;
  }
  for (uint32_t i = 0; i < count; ++i) {
    ++indices_;
    const uint16_t pack = install::LoadBigU16(data.data() + i * 2);
    if (pack != record[i]) {
      failures_.Fail("%s %s index %u: pack %u, record %u", name_.c_str(), what.c_str(), i, pack, record[i]);
    }
  }
}

void ModelCheck::Geometry(uint32_t at, const sg::ndGeometry_s& node, const std::string& here) {
  const uint32_t switches = r_.U8(at + 16);
  Same(here + " numSwitchConditions", switches, node.numSwitchConditions);
  for (uint32_t i = 0; i < switches && i < sg::kGeometryMaxSwitches; ++i) {
    Same(here + " switch id", r_.I16(at + 0x2C + i * 2), node.switchIds[i]);
    Same(here + " switch value", r_.I16(at + 0x34 + i * 2), node.switchValues[i]);
  }
  Same(here + " primitiveType", r_.U8(at + 17) == sg::kPrimitiveStrip, node.primitiveType == sg::kPrimitiveStrip);
  Same(here + " numIndices", r_.U32(at + 20), node.numIndices);
  Same(here + " numPrimitives", r_.U32(at + 24), node.numPrimitives);
  Same(here + " flags", uint32_t(r_.U16(at + 28)), node.flags);
  Same(here + " numUserVertices", r_.U32(at + 32), node.numUserVertices);
  SameVec(here + " centre", at + 60, node.centre);
  SameFloats(here + " lodDistances", at + 156, node.lodDistances, sg::kGeometryLodDistances);
  SameFloats(here + " tessellationParams", at + 184, node.tessellationParams, 2);
  SameFloats(here + " tessellationRamp", at + 192, node.tessellationRamp, 4);
  Same(here + " shadowTrim", r_.U32(at + 216), node.shadowTrim);
  if (r_.Pointer(at + 40)) {
    IndexList(here + " indices", at + 40, r_.U32(at + 20), node.indices);
    return;
  }
  for (uint32_t l = 0; l < sg::kGeometryLodLevels; ++l) {
    const uint16_t count = r_.Pointer(at + 72 + l * 4) ? r_.U16(at + 106 + l * 4) : 0;
    const std::string what = here + " lod " + std::to_string(l);
    Same(what + " numIndices", count, node.lods[l].numIndices);
    if (count != 0) {
      Same(what + " shadowTrim", r_.U16(at + 104 + l * 4), node.lods[l].shadowTrim);
      IndexList(what, at + 72 + l * 4, count, node.lods[l].indices);
    }
  }
}

void ModelCheck::CullNode(uint32_t at, const sg::ndVisGroup_s* node, const std::string& where) {
  if (node == nullptr) {
    Fail(where + ": the record has no cull node here");
    return;
  }
  const uint8_t type = r_.U8(at);
  Same(where + " type", type, node->type);
  const uint32_t targets = r_.U16(at + 2);
  Same(where + " targets", targets, node->targetNodeIdListSize);
  if (const std::optional<uint32_t> list = r_.DataPointer(at + 4)) {
    for (uint32_t i = 0; i < targets && i < node->targetNodeIdListSize; ++i) Same(where + " target", r_.U16(*list + i * 2), node->targetNodeIdList[i]);
  }
  if (type == sg::kVisAABB && node->type == sg::kVisAABB) {
    const auto& box = *reinterpret_cast<const sg::ndVisGroupAABB_s*>(node);
    SameVec(where + " boundsMin", at + 20, box.boundsMin);
    SameVec(where + " boundsMax", at + 32, box.boundsMax);
  }
  const sg::ndVisGroup_s* child = node->child;
  uint32_t k = 0;
  for (std::optional<uint32_t> c = r_.DataPointer(at + 8); c; c = r_.DataPointer(*c + 12), ++k) {
    if (child == nullptr) {
      Fail(where + ": the record has fewer cull children");
      return;
    }
    CullNode(*c, child, where + "." + std::to_string(k));
    child = child->sibling;
  }
  if (child != nullptr) {
    Fail(where + ": the record has more cull children");
  }
}

void ModelCheck::Locators(uint32_t at, const db::dbLocator_s& record) {
  const uint32_t count = r_.U32(at);
  Same("locators", count, record.numLocators);
  for (uint32_t i = 0; i < count && i < record.numLocators; ++i) {
    const uint32_t e = at + 4 + i * 52;
    const db::dbLocatorUnit_s& unit = record.units[i];
    Same("locator id", r_.U16(e), unit.id);
    Same("locator joint", r_.I16(e + 2), unit.joint);
    SameFloats("locator " + std::to_string(i) + " matrix", e + 4, &unit.mtx[0][0], 12);
  }
}

// The volumes, stepped by their size as the console steps them (0 for the last).
void ModelCheck::Volumes(uint32_t at, const db::dbModelVolumeList_s& record) {
  const int32_t count = r_.I32(at);
  Same("volumes", count, record.count);
  SameFloat("volume cull radius", r_.F32(at + 4), record.cullRadius);
  uint32_t e = at + 8;
  for (int32_t i = 0; i < count && i < record.count; ++i) {
    const db::dbModelVolumeRecord_s& v = record.volumes[i];
    const std::string where = "volume " + std::to_string(i);
    const uint8_t type = r_.U8(e);
    const uint8_t size = r_.U8(e + 1);
    Same(where + " type", type, v.unit.type);
    Same(where + " is the last", size == 0, v.unit.size == 0);
    Same(where + " switchId", r_.I16(e + 2), v.unit.switchId);
    Same(where + " surfaceMask", r_.U32(e + 4), v.unit.surfaceMask);
    Same(where + " joint", r_.I16(e + 8), v.unit.joint);
    Same(where + " surfaceFlags", r_.U16(e + 10), v.unit.surfaceFlags);
    Same(where + " surfaceType", r_.U8(e + 12), v.unit.surfaceType);
    Same(where + " spare", r_.U8(e + 13) | r_.U8(e + 14) | r_.U8(e + 15), 0);
    SameFloat(where + " radius", r_.F32(e + 16), v.unit.radius);
    uint32_t own = 32;
    if (type == db::kVolumeTypeCylinder) {
      SameFloat(where + " height", r_.F32(e + 20), v.cylinder.height);
      SameVec(where + " base", e + 24, v.cylinder.base);
      SameVec(where + " axis", e + 36, v.cylinder.axis);
      own = 48;
    } else {
      SameVec(where + " centre", e + 20, v.sphere.centre);
      if (type == db::kVolumeTypeWithMaterial) {
        Same(where + " material", r_.U32(e + 32), v.sphere.material);
        own = 36;
      }
    }
    e += size != 0 ? size : own;
  }
}

void ModelCheck::Extent(uint32_t at, const db::dbExtent_s& record) {
  SameFloat("extent proximitySphereRadius", r_.F32(at), record.proximitySphereRadius);
  SameVec("extent boundingSphereCentre", at + 4, record.boundingSphereCentre);
  SameFloat("extent boundingSphereRadius", r_.F32(at + 16), record.boundingSphereRadius);
  SameVec("extent boundingCylinderOffset", at + 20, record.boundingCylinderOffset);
  SameFloat("extent boundingCylinderHeight", r_.F32(at + 32), record.boundingCylinderHeight);
  SameFloat("extent boundingCylinderRadius", r_.F32(at + 36), record.boundingCylinderRadius);
  SameVec("extent boundingBoxMin", at + 40, record.boundingBoxMin);
  SameVec("extent boundingBoxMax", at + 52, record.boundingBoxMax);
}

// The joint map: 77 entries, or 76 in a 76 byte slot (the record's last then none).
void ModelCheck::JointMap(uint32_t at, uint32_t bytes, const db::dbJointMap_s& record) {
  const uint32_t count = std::min(bytes, db::kJointMapReferences);
  for (uint32_t i = 0; i < db::kJointMapReferences; ++i) {
    Same("joint map " + std::to_string(i), i < count ? r_.U8(at + i) : db::kNoJointMapEntry, record.joints[i]);
  }
}

void ModelCheck::Switches(uint32_t at, const db::dbModelSwitches_s& record) {
  const uint32_t count = r_.U8(at);
  Same("switches", count, record.numSwitches);
  Same("switches byte 1", r_.U8(at + 1), record.unknown_01);
  Same("switches bytes 2 and 3", r_.U16(at + 2), 0);
  for (uint32_t i = 0; i < count; ++i) {
    Same("switch " + std::to_string(i), (r_.U8(at + 4 + (i >> 3)) >> (i & 7u)) & 1u, (record.present[i >> 3] >> (i & 7u)) & 1u);
  }
}

void ModelCheck::Lights(uint32_t at, const db::dbLightVolumes_s& record) {
  const uint32_t count = r_.U32(at + 4);
  Same("lights", count, record.numLights);
  const std::optional<uint32_t> lights = r_.DataPointer(at);
  for (uint32_t i = 0; lights && i < count && i < static_cast<uint32_t>(record.numLights); ++i) {
    const uint32_t e = *lights + i * 100;
    const db::dbLightVolume_s& light = record.lights[i];
    const std::string where = "light " + std::to_string(i);
    Same(where + " type", r_.I32(e), light.type);
    SameVec(where + " position", e + 4, light.position);
    SameFloat(where + " radius", r_.F32(e + 16), light.radius);
    SameFloats(where + " colour", e + 20, light.colour, 4);
    Same(where + " joint", r_.I32(e + 36), light.joint);
    SameVec(where + " direction", e + 40, light.direction);
    SameVec(where + " up", e + 52, light.up);
    SameFloat(where + " fov", r_.F32(e + 64), light.fov);
    SameFloat(where + " attenuationDistance", r_.F32(e + 68), light.attenuationDistance);
    Same(where + " isMain", r_.U32(e + 72), light.isMain);
    Same(where + " colourTexture", r_.I32(e + 76), light.colourTexture);
    Same(where + " noiseTexture", r_.I32(e + 80), light.noiseTexture);
    const uint32_t keys = r_.DataPointer(e + 84) ? r_.U32(e + 88) : 0;
    Same(where + " keyframes", keys, light.numKeyframes);
    if (const std::optional<uint32_t> list = r_.DataPointer(e + 84)) SameFloats(where + " keyframedIntensity", *list, light.keyframedIntensity, std::min(keys, light.numKeyframes));
    SameFloat(where + " animationDurationSecs", r_.F32(e + 92), light.animationDurationSecs);
    SameFloat(where + " animationTimestepSecs", r_.F32(e + 96), light.animationTimestepSecs);
  }
  TextureUnit("light textures", at + 8, record.textures);
}

// A link of the vertex path (a node pointer slot of the pack) against the record's: the same node, by its index, or
// both none.
void ModelCheck::NodeLink(const std::string& what, uint32_t slot, uint32_t nodes, const db::dbVertexPath_s& record, const db::dbVertexPathNode_s* link) {
  ++pathLinks_;
  const std::optional<uint32_t> target = r_.DataPointer(slot);
  const int64_t offset = target ? static_cast<int64_t>(*target) - nodes : -60;
  const int64_t pack = offset / 60;
  const int64_t have = link != nullptr ? link - record.vertexNodeList.get() : -1;
  if (offset < -60 || offset % 60 != 0) {
    Fail(what + " points at no node in the pack");
  }
  Same(what + " (node index)", pack, have);
}

// A node index list (an int32 a node) against the record's.
void ModelCheck::IndexList(const std::string& what, uint32_t at, const Ptr<int32_t>& list, int32_t count) {
  const uint32_t packCount = r_.U32(at + 4);
  Same(what + " count", packCount, count);
  const std::optional<uint32_t> table = r_.DataPointer(at);
  for (uint32_t i = 0; table && i < packCount && i < static_cast<uint32_t>(count); ++i) {
    Same(what + "[" + std::to_string(i) + "]", r_.I32(*table + i * 4), list[i]);
  }
}

// The vertex path (the beta PDB's dbVertexPath_s, dbVertexPathNode_s and dbVertexPathInfo_s at their offsets).
// The garden setup (unit 10, diggablesurface_inst.cpp and diggablesurface_render.cpp read it): the vertices along a side
// and every vertex record's six floats, then the perimeter, long grass and water meshes: their boxes, counts and texture
// set names, every vertex's position (the first element of each layout, three floats) and every index (16 bit, the long
// grass's 32 bit).
void ModelCheck::GardenSetup(uint32_t at, const db::dbGardenSetup_s& record) {
  constexpr uint32_t kFields = 6;
  const uint32_t side = r_.U32(at);
  Same("garden setup row stride", side, record.rowStride);
  const std::span<const uint8_t> vertices = TargetBytes(at + 8);
  const uint64_t count = uint64_t(side) * side;
  if (count != 0 && record.vertices == nullptr) {
    Fail("garden setup has no vertex records");
  }
  for (uint64_t v = 0; record.vertices != nullptr && v < count && (v + 1) * kFields * 4 <= vertices.size(); ++v) {
    const float* fields = &record.vertices[v].height;
    for (uint32_t f = 0; f < kFields; ++f) {
      SameFloat("garden setup vertex " + std::to_string(v) + " field " + std::to_string(f), install::LoadBigF32(vertices.data() + (v * kFields + f) * 4), fields[f]);
    }
  }
  GardenMeshes("garden setup perimeter", at + 12, 108, 40, 2, record.perimeterMeshes.get(), record.perimeterCount, sizeof(db::dbGardenPerimeterVertex_s) / 4);
  GardenMeshes("garden setup long grass", at + 20, 104, 24, 4, record.patchMeshes.get(), record.patchCount, sizeof(db::dbGardenLongGrassVertex_s) / 4);
  GardenMeshes("garden setup water", at + 28, 104, 12, 2, record.waterMeshes.get(), record.waterCount, sizeof(db::dbGardenWaterVertex_s) / 4);
}

// The A* grid: its sides, its cell size and every node's position and two words (16 byte records at the pointer at +12).
void ModelCheck::AStar(uint32_t at, const db::dbAStar_s& record) {
  Same("A* grid width", r_.I32(at), record.width);
  Same("A* grid height", r_.I32(at + 4), record.height);
  Same("A* grid cell", r_.I32(at + 8), record.cell);
  const std::optional<uint32_t> nodes = r_.DataPointer(at + 12);
  const uint64_t count = uint64_t(static_cast<uint32_t>(record.width)) * static_cast<uint32_t>(record.height);
  if (count != 0 && (record.nodes == nullptr || !nodes)) {
    Fail("A* grid has no nodes");
    return;
  }
  for (uint64_t i = 0; i < count; ++i) {
    const uint32_t e = *nodes + static_cast<uint32_t>(i) * 16;
    const db::dbAStarNode_s& node = record.nodes[i];
    SameVec("A* node " + std::to_string(i) + " position", e, node.position);
    Same("A* node " + std::to_string(i) + " word", r_.U16(e + 12), node.unknown_0C);
    Same("A* node " + std::to_string(i) + " flags", r_.U16(e + 14), node.flags);
  }
}

// The mould: its bounds, every vertex and every triangle.
void ModelCheck::Mould(uint32_t at, const db::dbMoldGeometry_s& record) {
  Same("mould vertices", std::byteswap(r_.U32(at + 4)), record.vertexCount);
  Same("mould triangles", r_.U32(at + 12), record.count);
  SameVec("mould min", at + 16, record.boundA);
  SameVec("mould max", at + 28, record.boundB);
  const std::optional<uint32_t> vertices = r_.DataPointer(at);
  const std::optional<uint32_t> triangles = r_.DataPointer(at + 8);
  for (uint32_t i = 0; vertices && i < record.vertexCount; ++i) {
    const db::dbMoldVertex_s& vertex = record.vertices[i];
    SameVec("mould vertex " + std::to_string(i), *vertices + i * 16, {vertex.x, vertex.y, vertex.z});
    Same("mould vertex value", r_.U32(*vertices + i * 16 + 12), std::bit_cast<uint32_t>(vertex.value));
  }
  for (uint32_t i = 0; triangles && i < record.count; ++i) {
    for (uint32_t corner = 0; corner < 3; ++corner) Same("mould triangle corner", r_.U32(*triangles + i * 16 + corner * 4), record.triangles[i].index[corner]);
    Same("mould triangle layer", r_.U32(*triangles + i * 16 + 12), record.triangles[i].type);
  }
}

// A list of a triangle hits unit (a count and a pointer): every triangle.
void ModelCheck::TriangleHitList(const std::string& what, uint32_t entry, const db::dbTriHitPrimArray_s& triangles) {
  Same(what + " triangles", r_.U32(entry), triangles.count);
  const std::optional<uint32_t> list = r_.DataPointer(entry + 4);
  for (uint32_t i = 0; list && i < triangles.count; ++i) {
    const uint32_t from = *list + i * 20;
    const db::dbTriHitPrim_s& triangle = triangles.prims[i];
    for (uint32_t corner = 0; corner < 3; ++corner) Same(what + " corner", r_.U32(from + corner * 4), triangle.corner[corner]);
    Same(what + " surface", r_.U32(from + 12), triangle.surfaceMask);
    Same(what + " group", r_.U8(from + 16), triangle.group);
    Same(what + " surface type", r_.U8(from + 17), triangle.surfaceType);
    Same(what + " spare bytes", r_.U16(from + 18), uint16_t{0});
  }
}

// The triangle hits: every position, then every unit's head, the grid of a cubes one and the joint of the other kind,
// and all their triangles.
void ModelCheck::TriangleHits(uint32_t at, const db::dbTriHit_s& record) {
  Same("triangle hit units", r_.I32(at), record.numUnits);
  Same("triangle hit position type", r_.U8(at + 4), record.posArray.type);
  Same("triangle hit position stride", r_.U8(at + 6), record.posArray.stride);
  Same("triangle hit positions", r_.U32(at + 8), record.posArray.numPositions);
  const std::optional<uint32_t> positions = r_.DataPointer(at + 12);
  for (uint32_t i = 0; positions && i < record.posArray.numPositions; ++i) {
    SameVec("triangle hit position " + std::to_string(i), *positions + i * 12, record.posArray.positions[i]);
  }
  uint32_t e = at + 16;
  const uint8_t* next = reinterpret_cast<const uint8_t*>(&record + 1);
  for (int32_t i = 0; i < record.numUnits; ++i) {
    const std::string what = "triangle hit unit " + std::to_string(i);
    const auto& unit = *reinterpret_cast<const db::dbTriHitUnit_s*>(next);
    Same(what + " type", r_.U8(e), unit.type);
    Same(what + " surface mask", r_.U32(e + 4), unit.surfaceMask);
    Same(what + " id", r_.U32(e + 12), unit.id);
    if (unit.type == db::kTriHitTypeJoint) {
      const auto& joint = reinterpret_cast<const db::dbTriHitJoint_s&>(unit);
      Same(what + " joint", r_.U32(e + 24), joint.joint);
      TriangleHitList(what, e + 16, joint.prims);
    } else {
      const auto& cubes = reinterpret_cast<const db::dbTriHitBanjoCubes_s&>(unit);
      for (uint32_t axis = 0; axis < 3; ++axis) {
        Same(what + " low cell", r_.I32(e + 16 + axis * 4), cubes.lowCell[axis]);
        Same(what + " high cell", r_.I32(e + 28 + axis * 4), cubes.highCell[axis]);
        Same(what + " origin", r_.I32(e + 56 + axis * 4), cubes.origin[axis]);
      }
      Same(what + " row", r_.I32(e + 40), cubes.rowStride);
      Same(what + " layer", r_.I32(e + 44), cubes.layerStride);
      Same(what + " cells", r_.U32(e + 48), cubes.numArrays);
      Same(what + " cell size", r_.I32(e + 52), cubes.cellSize);
      for (uint32_t cell = 0; cell < cubes.numArrays; ++cell) {
        TriangleHitList(what + " cell " + std::to_string(cell), e + 68 + cell * 8, cubes.arrays[cell]);
      }
    }
    e += r_.U32(e + 8);
    next += unit.size;
  }
}

void ModelCheck::GardenMeshes(const std::string& what, uint32_t list, uint32_t recordBytes, uint32_t stride, uint32_t indexBytes, const db::dbGardenMesh_s* meshes, int32_t count, size_t vertexFloats) {
  Same(what + " count", r_.U32(list + 4), count);
  const std::optional<uint32_t> records = r_.DataPointer(list);
  for (int32_t i = 0; records && meshes != nullptr && i < count && static_cast<uint32_t>(i) < r_.U32(list + 4); ++i) {
    const uint32_t e = *records + static_cast<uint32_t>(i) * recordBytes;
    const db::dbGardenMesh_s& mesh = meshes[i];
    const std::string where = what + " " + std::to_string(i);
    SameVec(where + " min", e, mesh.min);
    SameVec(where + " max", e + 12, mesh.max);
    if (recordBytes > 104) {
      SameText(where + " texture set", r_.StringAt(e + 104), mesh.setName.get());
    }
    const uint32_t vertexCount = r_.U32(e + 28), indexCount = r_.U32(e + 36);
    const std::span<const uint8_t> vertices = TargetBytes(e + 24), indices = TargetBytes(e + 32);
    if (vertices.size() < uint64_t(vertexCount) * stride || indices.size() < uint64_t(indexCount) * indexBytes) {
      Same(where + " vertex count (no data)", 0, mesh.numVertices);
      continue;
    }
    Same(where + " vertex count", vertexCount, mesh.numVertices);
    Same(where + " index count", indexCount, mesh.numIndices);
    const auto* recordVertices = static_cast<const float*>(mesh.vertices.get());
    for (uint32_t v = 0; recordVertices != nullptr && v < vertexCount && v < static_cast<uint32_t>(mesh.numVertices); ++v) {
      for (uint32_t k = 0; k < 3; ++k) {
        SameFloat(where + " vertex " + std::to_string(v) + " position", install::LoadBigF32(vertices.data() + size_t(v) * stride + k * 4), recordVertices[v * vertexFloats + k]);
      }
      ++vertexValues_;
    }
    for (uint32_t k = 0; mesh.indices != nullptr && k < indexCount && k < static_cast<uint32_t>(mesh.numIndices); ++k) {
      const uint32_t index = indexBytes == 4 ? install::LoadBigU32(indices.data() + size_t(k) * 4) : install::LoadBigU16(indices.data() + size_t(k) * 2);
      Same(where + " index " + std::to_string(k), index, mesh.indices[k]);
      ++indices_;
    }
  }
}

void ModelCheck::VertexPath(uint32_t at, const db::dbVertexPath_s& record) {
  SameFloat("vertex path versionId", r_.F32(at), record.versionId);
  const uint32_t count = r_.U32(at + 8);
  Same("vertex path nodes", count, record.vertexNodeListSize);
  const std::optional<uint32_t> nodes = r_.DataPointer(at + 4);
  for (uint32_t i = 0; nodes && i < count && i < static_cast<uint32_t>(record.vertexNodeListSize); ++i) {
    const uint32_t e = *nodes + i * 60;
    const db::dbVertexPathNode_s& node = record.vertexNodeList[i];
    const std::string where = "vertex path node " + std::to_string(i);
    ++pathNodes_;
    Same(where + " type", r_.U32(e), node.type);
    Same(where + " pathType", r_.U32(e + 4), node.pathType);
    Same(where + " size", r_.U32(e + 8), node.size);
    Same(where + " tier", r_.U16(e + 12), node.tier);
    Same(where + " pathId", r_.U16(e + 14), node.pathId);
    Same(where + " eventId", r_.U16(e + 16), node.eventId);
    // +18, two bytes of padding the export left as they were in memory (not always 0), is no field.
    SameVec(where + " pos", e + 20, node.pos);
    SameVec(where + " normal", e + 32, node.normal);
    Same(where + " distanceToDest[0]", r_.U16(e + 44), node.distanceToDest[0]);
    Same(where + " distanceToDest[1]", r_.U16(e + 46), node.distanceToDest[1]);
    const uint32_t links = r_.U32(e + 52);
    Same(where + " connectedNodePtrListSize", links, node.connectedNodePtrListSize);
    const std::optional<uint32_t> list = r_.DataPointer(e + 48);
    for (uint32_t k = 0; list && k < links && k < static_cast<uint32_t>(node.connectedNodePtrListSize); ++k) {
      NodeLink(where + " connectedNodePtrList[" + std::to_string(k) + "]", *list + k * 4, *nodes, record, node.connectedNodePtrList[k]);
    }
    NodeLink(where + " tierTransitionNodePtr", e + 56, *nodes, record, node.tierTransitionNodePtr);
  }
  const uint32_t pathCount = r_.U32(at + 16);
  Same("vertex path paths", pathCount, record.vertexPathListSize);
  const std::optional<uint32_t> paths = r_.DataPointer(at + 12);
  for (uint32_t i = 0; paths && i < pathCount && i < static_cast<uint32_t>(record.vertexPathListSize); ++i) {
    const uint32_t e = *paths + i * 20;
    const db::dbVertexPathInfo_s& path = record.vertexPathList[i];
    const std::string where = "vertex path path " + std::to_string(i);
    Same(where + " mayaPathId", r_.I32(e), path.mayaPathId);
    Same(where + " pathType", r_.U32(e + 4), path.pathType);
    Same(where + " pathSize", r_.U32(e + 8), path.pathSize);
    Same(where + " numPerchPoints", r_.U16(e + 12), path.numPerchPoints);
    Same(where + " tier", r_.U16(e + 14), path.tier);
    Same(where + " numEntryPoints", r_.U16(e + 16), path.numEntryPoints);
    Same(where + " numExitPoints", r_.U16(e + 18), path.numExitPoints);
  }
  IndexList("vertex path entry points", at + 20, record.entryPointNodeIdxList, record.entryPointNodeIdxListSize);
  IndexList("vertex path exit points", at + 28, record.exitPointNodeIdxList, record.exitPointNodeIdxListSize);
  IndexList("vertex path event points", at + 36, record.eventPointNodeIdxList, record.eventPointNodeIdxListSize);
}

}  // namespace

// The renderer's calls the texture loader makes for a model's own textures: no renderer runs in the check.
namespace detip::native::render {

TextureId renderFindInstalledTexture([[maybe_unused]] Aid aid, [[maybe_unused]] std::string_view name) {
  return {};
}

void renderLoadInstalledTexture([[maybe_unused]] TextureId texture) {}

void renderReleaseInstalledTexture([[maybe_unused]] TextureId texture) {}

}  // namespace detip::native::render

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: model_check <game folder holding Beta> <install content folder> [--convert] [--every <n>] [--only <text>] [--vertex-paths] [--write <folder>]\n");
    return 2;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  bool convert = false;
  uint32_t every = 1;
  std::string only;
  bool vertexPathsOnly = false;
  fs::path write;
  for (int i = 3; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "--convert") convert = true;
    if (arg == "--every" && i + 1 < argc) every = std::max(1, std::atoi(argv[++i]));
    if (arg == "--only" && i + 1 < argc) only = argv[++i];
    if (arg == "--vertex-paths") vertexPathsOnly = true;
    if (arg == "--write" && i + 1 < argc) write = argv[++i];
  }
  detip::tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("model") == 0) {
    std::printf("model_check: skipped (no pack in %s or no models in %s)\n", game.string().c_str(), content.string().c_str());
    return 77;
  }
  // The shared textures by name, for the converter (--convert): their aid and installed file.
  const install::TextureLookup textures = [&](const std::string& name) -> std::optional<std::pair<std::string, std::string>> {
    const int32_t row = index.FindName(name);
    if (row < 0 || index.Row(static_cast<uint32_t>(row)).file.empty()) return std::nullopt;
    const native::assets::IndexRow& r = index.Row(static_cast<uint32_t>(row));
    return std::make_pair(native::assets::AidText(r.aid), r.file);
  };

  // The shared textures' PNGs the converter embeds (--convert), made from their caffs in the pack.
  install::SharedTexturePngs texturePngs([&](const std::string& name) -> std::optional<install::Caff> {
    const int32_t row = index.FindName(name);
    return row < 0 ? std::nullopt : pack.WholeCaff(index.Row(static_cast<uint32_t>(row)).aid);
  });

  Failures failures;
  detip::tests::GltfMaterialCheck materials;
  if (!materials.Open(DETIP_MODEL_MATERIALS)) failures.Fail("the material table %s could not be read", DETIP_MODEL_MATERIALS);
  uint32_t models = 0;
  uint32_t refused = 0;
  uint64_t values = 0, nodes = 0, indices = 0, vertexValues = 0, pathNodes = 0, pathLinks = 0;
  uint32_t vertexPaths = 0;
  std::unordered_map<int32_t, uint32_t> left;
  uint32_t seen = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (!IsModelType(row.type) || row.aid == 0) continue;
    if (!only.empty() && row.name.find(only) == std::string::npos) continue;
    if (seen++ % every != 0) continue;
    std::optional<install::Caff> caff = pack.WholeCaff(row.aid);
    if (!caff || caff->assets.empty()) {
      failures.Fail("%s: not in the pack", row.name.c_str());
      continue;
    }
    const bool hasVertexPath = HasUnit(AssetReader(*caff, 0), db::kUnitTypeVertexPath);
    if (vertexPathsOnly && !hasVertexPath) continue;
    native::assets::Loaded loaded;
    std::string problem;
    const std::string glbFile = row.file.empty() ? row.type + "/" + row.name + ".glb" : row.file;
    const fs::path file = content / glbFile;
    const native::assets::LoadRequest request{row, file, index};
    bool ok = false;
    std::vector<uint8_t> glb;
    if (convert) {
      const install::TextureOwner owner{row.name, row.type, native::assets::AidText(row.aid)};
      install::ConvertedModel converted = install::ConvertModel(*caff, owner, textures, &texturePngs);
      if (!converted.problem.empty()) {
        failures.Fail("%s: the converter refused it: %s", row.name.c_str(), converted.problem.c_str());
        continue;
      }
      ok = native::assets::LoadModelGlb(converted.glb, request, loaded, &problem);
      glb = std::move(converted.glb);
      if (!write.empty()) {
        const fs::path to = write / glbFile;
        fs::create_directories(to.parent_path());
        std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(glb.data()), static_cast<std::streamsize>(glb.size()));
      }
    } else {
      ok = native::assets::LoadModel(request, loaded, &problem);
      glb = detip::tests::ReadFile(file).value_or(std::vector<uint8_t>());
    }
    materials.Check(glb, content, row.name, failures);
    if (!ok) {
      ++refused;
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    ModelCheck check(*caff, row.name, failures);
    check.Run(*static_cast<const db::dbModel_s*>(loaded.data));
    values += check.Values();
    nodes += check.Nodes();
    indices += check.Indices();
    vertexValues += check.Vertices();
    pathNodes += check.PathNodes();
    pathLinks += check.PathLinks();
    vertexPaths += hasVertexPath ? 1 : 0;
    for (const auto& [id, n] : check.UnitsLeft()) left[id] += n;
    loaded.release(loaded.data);
    ++models;
  }
  std::printf("model_check: %u models%s, %llu draw nodes, %llu values, %llu indices, %llu vertex components compared; %u refused\n", models, convert ? " (converted from the pack)" : "", static_cast<unsigned long long>(nodes), static_cast<unsigned long long>(values), static_cast<unsigned long long>(indices), static_cast<unsigned long long>(vertexValues), refused);
  std::printf("model_check: %u vertex paths, %llu path nodes and %llu links compared\n", vertexPaths, static_cast<unsigned long long>(pathNodes), static_cast<unsigned long long>(pathLinks));
  std::printf("model_check: glTF materials of %llu primitives, %llu with a material, %llu textures by role, %llu images, %llu UV values compared\n", static_cast<unsigned long long>(materials.primitives()), static_cast<unsigned long long>(materials.materials()), static_cast<unsigned long long>(materials.textures()), static_cast<unsigned long long>(materials.images()), static_cast<unsigned long long>(materials.uv_values()));
  for (const auto& [id, n] : left) {
    if (id < 0) {
      std::printf("  not installed yet: membranes in %u models\n", n);
    } else {
      std::printf("  not installed yet: unit %d in %u models\n", id, n);
    }
  }
  std::printf("model_check: %d failed\n", failures.Count());
  return failures.Count() == 0 ? 0 : 1;
}
