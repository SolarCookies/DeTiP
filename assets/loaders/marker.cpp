// The marker loader: a markers asset (what a level places: its props, the points pinatas come in at, its effects,
// sounds, regions, starting points and the objects placed by tag), installed as content/marker/<name>.json by the
// installer's marker converter (install/converters/marker.cpp, docs/native_install.md 2.4 and 10.4), given to
// the game as its native record: the list's markers, one marker::marker_s each (game/marker/marker_types.h), in one
// block, the type 0 marker last. markerListAlloc copies them into the scene's marker list, and every reader steps
// through it one record at a time.
//
// The json gives the markers in order, each its type by name and its fields by the record's member names:
//
//   {"asset": "aid_marker_pinata_game_newfrontend_garden", "aid": "...",
//    "markers": [{"type": "Avatar", "uniqueId": 12, "childId": 0, "pos": [...], "pyr": [...], "scale": 1, ...}]}
//
// A type is one of kMarkerTypeNames other than "Null" (the list ends after its last marker, where the loader adds the
// type 0 marker). Every field of the common part and of the type is read by name at its own width and kind: words and
// half words whole numbers in their range, floats numbers (or the bits of a value that is not a finite number as
// "0x7fc00000"), positions and rotations three floats, an asset id the name of an asset of the install (16 hex digits
// for one none has, empty for none), names text of at most 63 characters. A json lacking fields is refused naming
// every one it lacks (with its marker's place); a value its field cannot hold, or a type that is none, is refused
// naming it. Keys the type does not have are not read.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "core/native_alloc.h"
#include "game/marker/marker_types.h"

namespace detip::native::assets {

namespace {

namespace mk = marker;

// Reads a marker's fields from its json object by name, noting every name the object lacks and the first value that
// does not fit.
class Fill {
 public:
  Fill(const Index& index, std::vector<std::string>& missing, std::string& error) : index_(index), missing_(missing), error_(error) {}

  // The marker the next reads are for: its json object and its place ("markers[3] (Avatar)").
  void Begin(const nlohmann::json& object, std::string where) {
    object_ = &object;
    where_ = std::move(where);
  }

  void Read(std::string_view name, int32_t& out) { Whole(Need(name), name, &out, INT32_MIN, INT32_MAX); }
  void Read(std::string_view name, uint32_t& out) { Whole(Need(name), name, &out, 0, UINT32_MAX); }
  void Read(std::string_view name, uint16_t& out) { Whole(Need(name), name, &out, 0, UINT16_MAX); }
  void Read(std::string_view name, uint8_t& out) { Whole(Need(name), name, &out, 0, UINT8_MAX); }
  void Read(std::string_view name, int8_t& out) { Whole(Need(name), name, &out, INT8_MIN, INT8_MAX); }

  void Read(std::string_view name, float& out) { Float(Need(name), name, &out); }

  // An asset id: the eight bytes native modules keep, zero for an empty name.
  void Read(std::string_view name, uint8_t (&out)[mk::kAidSize]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    uint64_t aid = 0;
    const bool text = value->is_string();
    const bool empty = text && value->get_ref<const std::string&>().empty();
    if (!text || (!empty && !records::ParseAid(value->get_ref<const std::string&>(), index_, &aid))) {
      Bad(name, "not an asset of the install or 16 hex digits");
    }
    records::StoreAid(out, aid);
  }

  // A name: text of at most N - 1 characters, the rest of the array zero.
  template <size_t N>
  void Read(std::string_view name, char (&out)[N]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_string() || value->get_ref<const std::string&>().size() >= N) {
      Bad(name, std::format("not text of at most {} characters", N - 1));
      return;
    }
    const std::string& text = value->get_ref<const std::string&>();
    std::memset(out, 0, N);
    std::memcpy(out, text.data(), text.size());
  }

  // A position: three floats [x, y, z]; a rotation: three floats [pitch, yaw, roll].
  void Read(std::string_view name, ml::mlVec& out) {
    float values[3] = {};
    Floats(name, values, 3);
    out.x = values[0];
    out.y = values[1];
    out.z = values[2];
  }
  void Read(std::string_view name, ml::mlRot_s& out) {
    float values[3] = {};
    Floats(name, values, 3);
    out = {values[0], values[1], values[2]};
  }

  // A run of N floats.
  template <size_t N>
  void Read(std::string_view name, float (&out)[N]) {
    Floats(name, out, N);
  }

  void Bad(std::string_view name, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("{} \"{}\": {}", where_, name, why);
    }
  }

 private:
  const nlohmann::json* Need(std::string_view name) {
    const auto found = object_->find(std::string(name));
    if (found == object_->end()) {
      missing_.push_back(std::format("{} \"{}\"", where_, name));
      return nullptr;
    }
    return &*found;
  }

  template <typename T>
  void Whole(const nlohmann::json* value, std::string_view name, T* out, int64_t low, int64_t high) {
    if (value == nullptr) {
      return;
    }
    if (!value->is_number_integer()) {
      Bad(name, "not a whole number");
      return;
    }
    const int64_t number = value->get<int64_t>();
    if (number < low || number > high) {
      Bad(name, std::format("{} is out of its range", number));
      return;
    }
    *out = static_cast<T>(number);
  }

  void Float(const nlohmann::json* value, std::string_view name, float* out) {
    if (value == nullptr) {
      return;
    }
    if (value->is_number()) {
      *out = value->get<float>();
    } else if (!value->is_string() || !records::ParseFloat(value->get_ref<const std::string&>(), out)) {
      Bad(name, "not a number");
    }
  }

  void Floats(std::string_view name, float* out, size_t count) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_array() || value->size() != count) {
      Bad(name, std::format("not {} numbers", count));
      return;
    }
    for (size_t i = 0; i < count; ++i) {
      Float(&(*value)[i], name, &out[i]);
    }
  }

  const Index& index_;
  std::vector<std::string>& missing_;
  std::string& error_;
  const nlohmann::json* object_ = nullptr;
  std::string where_;
};

// ---------------------------------------------------------------------------------------------------------------------
// The fields of each type, by member name (the members of game/marker/marker_types.h)
// ---------------------------------------------------------------------------------------------------------------------

void FillAvatar(Fill& f, mk::marker_Avatar_Structure_s& x) {
  f.Read("modelAid", x.modelAid);
  f.Read("animAid", x.animAid);
  f.Read("animEventsAid", x.animEventsAid);
  f.Read("modelOverride", x.modelOverride);
  f.Read("alwaysVisible", x.alwaysVisible);
  f.Read("dontAnimateWhenCulled", x.dontAnimateWhenCulled);
}

void FillFields(Fill& f, mk::marker_s& m) {
  mk::marker_Common_Structure_s& c = m.common;
  f.Read("uniqueId", c.uniqueId);
  f.Read("childId", c.childId);
  f.Read("pos", c.pos);
  f.Read("pyr", c.pyr);
  f.Read("scale", c.scale);
  f.Read("onlyCreateOnHost", c.onlyCreateOnHost);
  f.Read("createLocalInNetGame", c.createLocalInNetGame);
  switch (c.markerId) {
    case 3:
      FillAvatar(f, m.avatar);
      break;
    case 6:
      f.Read("cue", m.soundSource.cue.hash);
      break;
    case 7: {
      mk::marker_Region_Structure_s& x = m.region;
      f.Read("regionId", x.regionId);
      f.Read("flags", x.flags);
      f.Read("radius", x.radius);
      f.Read("tag", x.tag);
      f.Read("cameraMode", x.cameraMode);
      f.Read("distance", x.distance);
      f.Read("pivot", x.pivot);
      f.Read("alert", x.alert);
      break;
    }
    case 8: {
      mk::marker_Obj_Structure_s& x = m.emitter;
      f.Read("aid", x.aid);
      f.Read("secondAid", x.secondAid);
      f.Read("unknown40", x.unknown_40);
      f.Read("unknown4C", x.unknown_4C);
      f.Read("unknown50", x.unknown_50);
      f.Read("unknown54", x.unknown_54);
      f.Read("unknown64", x.unknown_64);
      break;
    }
    case 11:
      f.Read("id", m.cameraStart.id);
      break;
    case 12: {
      mk::marker_RegionBox_Structure_s& x = m.regionBox;
      f.Read("regionId", x.regionId);
      f.Read("flags", x.flags);
      f.Read("radiusX", x.radiusX);
      f.Read("radiusY", x.radiusY);
      f.Read("radiusZ", x.radiusZ);
      f.Read("tag", x.tag);
      f.Read("cameraMode", x.cameraMode);
      f.Read("distance", x.distance);
      f.Read("pivot", x.pivot);
      f.Read("alert", x.alert);
      break;
    }
    case 13:
      f.Read("aid", m.avatarParams.aid);
      break;
    case 14:
      f.Read("height", m.fakeTarget.height);
      f.Read("radius", m.fakeTarget.radius);
      break;
    case 19:
      f.Read("moveName", m.cameraMoveTo.moveName);
      f.Read("posFocal", m.cameraMoveTo.posFocal);
      break;
    case 21:
      f.Read("spawnPoint", m.pinataSpawn.spawnPoint);
      f.Read("unknown30", m.pinataSpawn.unknown_30);
      f.Read("kind", m.pinataSpawn.kind);
      f.Read("entryType", m.pinataSpawn.entryType);
      break;
    case 25:
      f.Read("radius", m.pinataPlaceObj.radius);
      f.Read("groupAid", m.pinataPlaceObj.groupAid);
      break;
    case 26:
      f.Read("modelAid", m.cutsceneAnimal.modelAid);
      f.Read("animAid", m.cutsceneAnimal.animAid);
      f.Read("animName", m.cutsceneAnimal.animName);
      f.Read("cutsceneNum", m.cutsceneAnimal.cutsceneNum);
      break;
    case 27:
    case 37:
      f.Read("tag", m.pinataPlaceTag.tag);
      break;
    case 28:
      f.Read("chance", m.backgroundProp.chance);
      f.Read("tag1", m.backgroundProp.tags[0]);
      f.Read("tag2", m.backgroundProp.tags[1]);
      f.Read("tag3", m.backgroundProp.tags[2]);
      break;
    case 31:
      f.Read("group", m.startingPos.group);
      break;
    case 32:
      f.Read("playerIndex", m.racePodium.playerIndex);
      f.Read("racePos", m.racePodium.racePos);
      break;
    case 38:
      f.Read("aid", m.gardenFeature.aid);
      f.Read("snap", m.gardenFeature.snap);
      break;
    case 39:
      f.Read("nameAid", m.showContender.nameAid);
      f.Read("rank", m.showContender.rank);
      break;
    case 45:
      FillAvatar(f, m.raceHelper.avatar);
      f.Read("helperTag", m.raceHelper.helperTag);
      break;
    case 46:
      FillAvatar(f, m.showCrowd.avatar);
      f.Read("competitor", m.showCrowd.competitor);
      break;
    default:  // the types with no fields of their own
      break;
  }
}

// The type of a name, kMarkerTypeCount for none (the type 0 marker's "Null" is no type a marker of the json can be, nor
// is the port's own ModAvatar, which only a map edit adds).
uint32_t TypeOf(std::string_view name) {
  for (uint32_t type = mk::kMarkerTypeEnd + 1; type < mk::kMarkerTypeModAvatar; ++type) {
    if (name == mk::kMarkerTypeNames[type]) {
      return type;
    }
  }
  return mk::kMarkerTypeCount;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("markers") || !json["markers"].is_array()) {
    *problem = request.file.string() + " is not a markers json (markers)";
    return false;
  }
  const nlohmann::json& markers = json["markers"];
  // The markers and the type 0 marker after them, in one block of records.
  const size_t count = markers.size() + 1;
  const size_t bytes = count * sizeof(mk::marker_s);
  auto* list = static_cast<mk::marker_s*>(AllocateCleared(bytes, alignof(mk::marker_s)));
  if (list == nullptr) {
    *problem = "out of memory";
    return false;
  }
  std::vector<std::string> missing;
  std::string error;
  Fill fill(request.index, missing, error);
  for (size_t i = 0; i < markers.size(); ++i) {
    const nlohmann::json& object = markers[i];
    const nlohmann::json* name = object.is_object() && object.contains("type") ? &object["type"] : nullptr;
    const uint32_t type = name != nullptr && name->is_string() ? TypeOf(name->get_ref<const std::string&>()) : mk::kMarkerTypeCount;
    if (type == mk::kMarkerTypeCount) {
      if (error.empty()) {
        error = std::format("markers[{}] is no type (its \"type\" must be a marker type's name other than Null)", i);
      }
      continue;
    }
    list[i].common.markerId = static_cast<uint16_t>(type);
    fill.Begin(object, std::format("markers[{}] ({})", i, mk::kMarkerTypeNames[type]));
    FillFields(fill, list[i]);
  }
  // The type 0 marker as the console's lists end: unique id 1, scale 1.
  mk::marker_Common_Structure_s& end = list[markers.size()].common;
  end.markerId = mk::kMarkerTypeEnd;
  end.uniqueId = 1;
  end.scale = 1.0f;
  if (!missing.empty()) {
    std::string names;
    for (const std::string& item : missing) {
      names += std::format("{}{}", names.empty() ? "" : ", ", item);
    }
    *problem = std::format("{} lacks the field{} {}", request.file.string(), missing.size() == 1 ? "" : "s", names);
  } else if (!error.empty()) {
    *problem = std::format("{}: {}", request.file.string(), error);
  }
  if (!problem->empty()) {
    Free(list);
    return false;
  }
  out.kind = kKindRecords;
  out.data = list;
  out.dataSize = static_cast<uint32_t>(bytes);
  out.release = nullptr;  // one block from the native allocator
  return true;
}

}  // namespace

extern const Loader kLoaderMarker;
const Loader kLoaderMarker{
    .type = "marker",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
