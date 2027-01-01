// The cutscene loader: a cutscene asset (aid_cutscene_<name>), installed as content/cutscene/<name>.json and the glb of
// each object's animation beside it by the installer's cutscene converter (install/converters/cutscene.cpp,
// docs/native_install.md 10.4), given to the game as the native record db::dbCutscene_s (game/db/db_types.h): its
// length, its cameras (dbCutsceneCamera_s, each a dbCamera_s of nine float streams) and its objects
// (dbCutsceneAnimation_s, each its name, model scale, tag, flags and its animation, an anim::animBase built from its glb
// as the anim loader builds an animation asset's, anim_glb.h). The cutscene player reads the record by its members; the
// Types table's cutscene callbacks initialise and release each object's animation as asset type 2 does.
//
// The json: "numFrames", "duration", "animations" (each "name", "modelScale", "tag", "flags" and "animation", its glb
// from the json's folder) and "cameras" (each "name", "position" three streams, "rotation" four, "lens" and "aspect",
// each stream {"duration", "keys"}). Refused, naming it: a missing field, a value out of its member's range, a name
// longer than 127 characters, more than 255 objects or cameras, an animation glb the anim loader refuses.

#include <cstring>
#include <filesystem>
#include <format>
#include <string>
#include <utility>

#include "assets/loaders/anim_glb.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/record_json.h"
#include "core/native_alloc.h"
#include "game/db/db_types.h"

namespace detip::native::assets {

namespace {

using db::dbCamera_s;
using db::dbCutscene_s;
using db::dbCutsceneAnimation_s;
using db::dbCutsceneCamera_s;
using db::dbFloatStream_s;

constexpr size_t kMostRecords = 255;  // the counts are bytes
constexpr size_t kPositionStreams = 3, kRotationStreams = 4;

// Everything the record owns given back: each object's animation block, each stream's keys, the arrays, the record.
void Release(void* data) {
  auto* const cutscene = static_cast<dbCutscene_s*>(data);
  for (uint32_t i = 0; cutscene->animations != nullptr && i < cutscene->numAnimations; ++i) {
    Free(cutscene->animations[i].asset.get());
  }
  for (uint32_t c = 0; cutscene->cameras != nullptr && c < cutscene->numCameras; ++c) {
    dbCamera_s& camera = cutscene->cameras[c].camera;
    for (dbFloatStream_s& stream : camera.position) DeleteArray(stream.keys.get());
    for (dbFloatStream_s& stream : camera.rotation) DeleteArray(stream.keys.get());
    DeleteArray(camera.lens.keys.get());
    DeleteArray(camera.aspect.keys.get());
  }
  DeleteArray(cutscene->animations.get());
  DeleteArray(cutscene->cameras.get());
  Delete(cutscene);
}

// One float stream from {"duration", "keys"}: the keys in a block of their own, none for an empty list.
void ReadStream(records::Json& fields, const nlohmann::json& object, const std::string& where, dbFloatStream_s& stream, uint32_t* bytes) {
  fields.Begin(object, where);
  fields.Read("duration", stream.duration);
  const nlohmann::json* keys = fields.Find("keys");
  if (keys == nullptr || !keys->is_array() || keys->size() > 0xFFFF) {
    fields.Refuse(std::format("{}: \"keys\" is not a list of at most 65535 numbers", where));
    return;
  }
  stream.numKeys = static_cast<uint16_t>(keys->size());
  if (keys->empty()) {
    return;
  }
  float* const values = NewArray<float>(keys->size());
  if (values == nullptr) {
    fields.Refuse("out of memory");
    return;
  }
  stream.keys = values;
  *bytes += static_cast<uint32_t>(keys->size() * sizeof(float));
  for (size_t k = 0; k < keys->size(); ++k) {
    if (!(*keys)[k].is_number()) {
      fields.Refuse(std::format("{}: key {} is not a number", where, k));
      return;
    }
    values[k] = (*keys)[k].get<float>();
  }
}

// A list of exactly `count` streams of a camera.
void ReadStreams(records::Json& fields, const nlohmann::json& camera, const char* name, const std::string& where, dbFloatStream_s* streams, size_t count, uint32_t* bytes) {
  const auto found = camera.find(name);
  if (found == camera.end() || !found->is_array() || found->size() != count) {
    fields.Refuse(std::format("{}: \"{}\" is not a list of {} streams", where, name, count));
    return;
  }
  for (size_t s = 0; s < count; ++s) {
    ReadStream(fields, (*found)[s], std::format("{} {} {}", where, name, s), streams[s], bytes);
  }
}

void ReadCamera(records::Json& fields, const nlohmann::json& object, size_t at, dbCutsceneCamera_s& camera, uint32_t* bytes) {
  const std::string where = std::format("camera {}", at);
  fields.Begin(object, where);
  fields.Read("name", camera.name);
  if (!object.is_object()) {
    return;
  }
  ReadStreams(fields, object, "position", where, camera.camera.position, kPositionStreams, bytes);
  ReadStreams(fields, object, "rotation", where, camera.camera.rotation, kRotationStreams, bytes);
  for (const auto& [name, stream] : {std::pair{"lens", &camera.camera.lens}, std::pair{"aspect", &camera.camera.aspect}}) {
    const auto found = object.find(name);
    if (found == object.end()) {
      fields.Refuse(std::format("{} lacks \"{}\"", where, name));
      continue;
    }
    ReadStream(fields, *found, std::format("{} {}", where, name), *stream, bytes);
  }
}

// An object and its animation, loaded from its glb beside the json.
void ReadAnimation(records::Json& fields, const nlohmann::json& object, size_t at, const std::filesystem::path& folder, dbCutsceneAnimation_s& animation, uint32_t* bytes) {
  fields.Begin(object, std::format("animation {}", at));
  fields.Read("name", animation.name);
  fields.Read("modelScale", animation.modelScale);
  fields.Read("tag", animation.tag);
  fields.Read("flags", animation.flags);
  const std::string file = fields.Text("animation");
  if (file.empty()) {
    return;
  }
  Loaded loaded;
  std::string problem;
  if (!LoadAnimationGlb(folder / std::filesystem::path(std::u8string(file.begin(), file.end())), loaded, &problem)) {
    fields.Refuse(std::format("animation {}: {}", at, problem));
    return;
  }
  animation.asset = loaded.data;
  *bytes += loaded.dataSize;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  records::Json fields(request.file);
  nlohmann::json document;
  if (!fields.Parse(&document, problem)) {
    return false;
  }
  const nlohmann::json* animations = fields.List(document, "animations");
  const nlohmann::json* cameras = fields.List(document, "cameras");
  if (!fields.Clean(problem)) {
    return false;
  }
  if (animations->size() > kMostRecords || cameras->size() > kMostRecords) {
    *problem = std::format("{}: {} animations and {} cameras, at most {} of each", request.file.string(), animations->size(), cameras->size(), kMostRecords);
    return false;
  }

  dbCutscene_s* const cutscene = New<dbCutscene_s>();
  if (cutscene == nullptr) {
    *problem = "out of memory";
    return false;
  }
  uint32_t bytes = static_cast<uint32_t>(sizeof(dbCutscene_s));
  fields.Begin(document, "the cutscene");
  fields.Read("numFrames", cutscene->numFrames);
  fields.Read("duration", cutscene->duration);
  if (!animations->empty()) {
    cutscene->animations = NewArray<dbCutsceneAnimation_s>(animations->size());
    cutscene->numAnimations = cutscene->animations != nullptr ? static_cast<uint8_t>(animations->size()) : 0;
    bytes += static_cast<uint32_t>(animations->size() * sizeof(dbCutsceneAnimation_s));
  }
  if (!cameras->empty()) {
    cutscene->cameras = NewArray<dbCutsceneCamera_s>(cameras->size());
    cutscene->numCameras = cutscene->cameras != nullptr ? static_cast<uint8_t>(cameras->size()) : 0;
    bytes += static_cast<uint32_t>(cameras->size() * sizeof(dbCutsceneCamera_s));
  }
  if (cutscene->numAnimations != animations->size() || cutscene->numCameras != cameras->size()) {
    fields.Refuse("out of memory");
  }
  const std::filesystem::path folder = request.file.parent_path();
  for (size_t i = 0; i < cutscene->numAnimations; ++i) {
    ReadAnimation(fields, (*animations)[i], i, folder, cutscene->animations[i], &bytes);
  }
  for (size_t c = 0; c < cutscene->numCameras; ++c) {
    ReadCamera(fields, (*cameras)[c], c, cutscene->cameras[c], &bytes);
  }
  if (!fields.Clean(problem)) {
    Release(cutscene);
    return false;
  }
  out.kind = kKindRecords;
  out.data = cutscene;
  out.dataSize = bytes;
  out.release = Release;
  return true;
}

}  // namespace

extern const Loader kLoaderCutscene;
const Loader kLoaderCutscene{
    .type = "cutscene",
    .load = Load,
};

}  // namespace detip::native::assets
