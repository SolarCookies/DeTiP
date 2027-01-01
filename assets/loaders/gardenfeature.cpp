// The gardenfeature loader: a garden feature asset (aid_gardenfeature_<name>), installed as
// content/gardenfeature/<name>.json by the installer's gardenfeature converter (install/converters/
// gardenfeature.cpp, docs/native_install.md 10.4), given to the game as the native record garden::gardenFeatureAsset_s
// (game/garden/garden_feature_types.h): its features in order, each the beta PDB's structure of its opCodeEnum with
// its members read by name. gardenFeatureInstAlloc copies them out and the garden feature scene controller places them.
//
// The json's "features": each {"opCodeEnum": <Surface, Tag or TagGroup>, <its members>}: a surface's tag, rasterStep
// and area (numVertices and its vertices, each x, y, z), a tag's tag, pos (x, y, z) and pyr (p, y, r), a tag group's
// tagGroupAid, pos, pyr and onlyAddTagsNotAlreadyPresent. "afterEnd" (features past the console's end, which no reader
// reached) is not loaded. A feature of another type, one lacking a member, an area of more than 50 vertices or counting
// more than it lists is refused, naming it.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "game/garden/garden_feature_types.h"

namespace detip::native::assets {

namespace {

using garden::gardenFeature_s;
using garden::gardenFeatureType_e;
using json = nlohmann::json;

// The object member `name` of a feature, which the reads go on in; null, refused, when the feature lacks it.
const json* Part(records::Json& fields, const json& feature, std::string_view name, const std::string& where) {
  const auto found = feature.is_object() ? feature.find(std::string(name)) : feature.end();
  if (found == feature.end() || !found->is_object()) {
    fields.Refuse(std::format("{} lacks the object \"{}\"", where, name));
    return nullptr;
  }
  fields.Begin(*found, std::format("{} {}", where, name));
  return &*found;
}

void ReadVec(records::Json& fields, const json& feature, std::string_view name, const std::string& where, ml::mlVec& out) {
  if (Part(fields, feature, name, where) != nullptr) {
    fields.Read("x", out.x);
    fields.Read("y", out.y);
    fields.Read("z", out.z);
  }
}

void ReadRot(records::Json& fields, const json& feature, std::string_view name, const std::string& where, ml::mlRot_s& out) {
  if (Part(fields, feature, name, where) != nullptr) {
    fields.Read("p", out.p);
    fields.Read("y", out.y);
    fields.Read("r", out.r);
  }
}

// A surface's members, its area's count and vertices last.
void ReadSurface(records::Json& fields, const json& feature, const std::string& where, garden::gardenFeature_Surface_Structure_s& surface) {
  fields.Read("tag", surface.tag);
  fields.Read("rasterStep", surface.rasterStep);
  const json* area = Part(fields, feature, "area", where);
  if (area == nullptr) {
    return;
  }
  fields.Read("numVertices", surface.area.count);
  const json* vertices = fields.List(*area, "vertices");
  if (vertices == nullptr) {
    return;
  }
  if (vertices->size() > cursor::kCursorAreaMaxVertices || surface.area.count > vertices->size()) {
    fields.Refuse(std::format("{} area: {} vertices counting {}, where an area holds at most {} and counts no more than it lists", where, vertices->size(), surface.area.count, cursor::kCursorAreaMaxVertices));
    return;
  }
  for (size_t v = 0; v < vertices->size(); ++v) {
    fields.Begin((*vertices)[v], std::format("{} area vertex {}", where, v));
    ml::mlVec& pos = surface.area.vertices[v].pos;
    fields.Read("x", pos.x);
    fields.Read("y", pos.y);
    fields.Read("z", pos.z);
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  garden::gardenFeatureAsset_s asset;
  const json* features = fields.List(document, "features");
  for (size_t i = 0; features != nullptr && i < features->size(); ++i) {
    const json& object = (*features)[i];
    const std::string where = std::format("feature {}", i);
    fields.Begin(object, where);
    const std::string type = fields.Text("opCodeEnum");
    gardenFeature_s& feature = asset.features.emplace_back();
    std::memset(&feature, 0, sizeof(feature));
    if (type == garden::kGardenFeatureTypeNames[1]) {
      feature.surface.sizeOf = sizeof(feature.surface);
      feature.surface.common.opCodeEnum = gardenFeatureType_e::gardenFeature_Surface;
      ReadSurface(fields, object, where, feature.surface);
    } else if (type == garden::kGardenFeatureTypeNames[2]) {
      feature.tag.sizeOf = sizeof(feature.tag);
      feature.tag.common.opCodeEnum = gardenFeatureType_e::gardenFeature_Tag;
      fields.Read("tag", feature.tag.tag);
      ReadVec(fields, object, "pos", where, feature.tag.pos);
      ReadRot(fields, object, "pyr", where, feature.tag.pyr);
    } else if (type == garden::kGardenFeatureTypeNames[3]) {
      feature.tagGroup.sizeOf = sizeof(feature.tagGroup);
      feature.tagGroup.common.opCodeEnum = gardenFeatureType_e::gardenFeature_TagGroup;
      fields.Read("tagGroupAid", feature.tagGroup.tagGroupAid);
      fields.Read("onlyAddTagsNotAlreadyPresent", feature.tagGroup.onlyAddTagsNotAlreadyPresent);
      ReadVec(fields, object, "pos", where, feature.tagGroup.pos);
      ReadRot(fields, object, "pyr", where, feature.tagGroup.pyr);
    } else if (!type.empty()) {
      fields.Refuse(std::format("{}: \"{}\" is not a type of gardenFeatureType_e a feature can be (Surface, Tag or TagGroup)", where, type));
    }
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(asset) + asset.features.size() * sizeof(gardenFeature_s));
  return fields.Give(std::move(asset), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderGardenfeature;
const Loader kLoaderGardenfeature{
    .type = "gardenfeature",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
