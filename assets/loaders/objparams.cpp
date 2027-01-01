// The objparams loader: an object parameters asset (what an object, a scene controller, a state, a mind or an avatar is
// built from), installed as content/objparams/<name>.json by the installer's objparams converter
// (install/converters/objparams.cpp, docs/native_install.md 2.4 and 10.4), given to the game as the native
// params structs of its class laid out as the class's meGetSize lays them out, which objParamsAssetOpenDuplicate copies
// and the class's construct reads by member.
//
// The json names the asset's kind (its class) and gives each part of its parameters as an object named after the
// part's struct, nested as the struct nests:
//
//   {"asset": "aid_objparams_pinata_scenecontrol_ambienttune", "aid": "...", "kind": "entitySceneControlPinataAmbientTune",
//    "size": 2384, "record": {"entitySceneControlPinataAmbientTune": {"base": {"__objParameters": {"tag": ...}, ...},
//                             "mainGarden": {"dayTunes": "aid_misc_pinata_audio_cuelist_ambienttune_tune_day", ...}}}}
//
// The kind picks the parts (objparams/objparams_members.h, the tables beside it); every member a part lists is read from
// the json by its path, at its own width: f32 a number (or the bits of a value that is not a finite number as
// "0x7fc00000"), the whole numbers in their range, char text of at most the member's count, an aid the name of an asset
// of the install (16 hex digits for one none has, empty for none), hex bytes as hex digits, a member of a count above one
// a json array of that many. What the game sets itself (the parameters' own aid, pointers) and the padding stay zero,
// and objParams_s.size is the native record's size. A json lacking members is refused naming every one it lacks; a
// value its member cannot hold is refused naming it.

#include <charconv>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "assets/loaders/objparams/objparams_members.h"
#include "core/native_alloc.h"

namespace detip::native::assets {

namespace {

using objparams::Kind;
using objparams::Member;
using objparams::Part;
using objparams::Placed;
using objparams::Scalar;

// Fills a record's parts from their json objects, member by member, noting every member it lacks and the first value
// that does not fit.
class RecordFill {
 public:
  RecordFill(const Index& index, uint16_t recordSize) : index_(index), recordSize_(recordSize) {}

  void Part(const Part& part, const nlohmann::json* object, uint8_t* at) {
    const std::string where = std::string(part.JsonName()) + ".";
    if (object == nullptr || !object->is_object()) {
      missing_.emplace_back(part.JsonName());
      return;
    }
    for (const Member& member : part.members) {
      if (member.scalar == Scalar::kSize) {
        std::memcpy(at + member.offset, &recordSize_, sizeof(recordSize_));
        continue;
      }
      if (!objparams::InJson(member.scalar)) {
        continue;  // the record is cleared: the game sets these, or they are padding
      }
      const nlohmann::json* value = Find(*object, member.path);
      if (value == nullptr) {
        missing_.push_back(where + std::string(member.path));
        continue;
      }
      Value(member, *value, at + member.offset, where);
    }
  }

  // False with *problem naming every member the json lacks, or the first value that does not fit.
  bool Clean(const std::filesystem::path& file, std::string_view kind, std::string* problem) const {
    if (!missing_.empty()) {
      std::string names;
      for (const std::string& name : missing_) {
        names += std::format("{}\"{}\"", names.empty() ? "" : ", ", name);
      }
      *problem = std::format("{} lacks the member{} {} its class \"{}\" needs", file.string(), missing_.size() == 1 ? "" : "s", names, kind);
      return false;
    }
    if (!error_.empty()) {
      *problem = std::format("{}: {}", file.string(), error_);
      return false;
    }
    return true;
  }

 private:
  // The json value at a member's path ("base.__objParameters.tag", "subGardens[1].dayTunes"), or null.
  static const nlohmann::json* Find(const nlohmann::json& object, std::string_view path) {
    const nlohmann::json* at = &object;
    while (!path.empty()) {
      const size_t dot = path.find('.');
      std::string_view step = path.substr(0, dot);
      path = dot == std::string_view::npos ? std::string_view() : path.substr(dot + 1);
      size_t index = SIZE_MAX;
      if (const size_t open = step.find('['); open != std::string_view::npos && step.back() == ']') {
        index = 0;
        for (const char c : step.substr(open + 1, step.size() - open - 2)) {
          index = index * 10 + static_cast<size_t>(c - '0');
        }
        step = step.substr(0, open);
      }
      if (!at->is_object()) {
        return nullptr;
      }
      const auto found = at->find(std::string(step));
      if (found == at->end()) {
        return nullptr;
      }
      at = &*found;
      if (index != SIZE_MAX) {
        if (!at->is_array() || index >= at->size()) {
          return nullptr;
        }
        at = &(*at)[index];
      }
    }
    return at;
  }

  void Bad(const std::string& where, const Member& member, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("member \"{}{}\": {}", where, member.path, why);
    }
  }

  void Value(const Member& member, const nlohmann::json& value, uint8_t* out, const std::string& where) {
    if (member.scalar == Scalar::kChar) {
      if (!value.is_string() || value.get_ref<const std::string&>().size() > member.count) {
        Bad(where, member, std::format("not text of at most {} characters", member.count));
        return;
      }
      const std::string& text = value.get_ref<const std::string&>();
      std::memcpy(out, text.data(), text.size());
      return;
    }
    if (member.scalar == Scalar::kHex) {
      Hex(member, value, out, where);
      return;
    }
    if (member.count == 1) {
      One(member, value, out, where);
      return;
    }
    if (!value.is_array() || value.size() != member.count) {
      Bad(where, member, std::format("not a list of {}", member.count));
      return;
    }
    for (uint32_t i = 0; i < member.count; ++i) {
      One(member, value[i], out + i * objparams::Width(member.scalar), where);
    }
  }

  void Hex(const Member& member, const nlohmann::json& value, uint8_t* out, const std::string& where) {
    if (!value.is_string() || value.get_ref<const std::string&>().size() != size_t(member.count) * 2) {
      Bad(where, member, std::format("not {} hex digits", member.count * 2));
      return;
    }
    const std::string& text = value.get_ref<const std::string&>();
    for (uint32_t i = 0; i < member.count; ++i) {
      uint32_t byte = 0;
      const auto result = std::from_chars(text.data() + 2 * i, text.data() + 2 * i + 2, byte, 16);
      if (result.ec != std::errc() || result.ptr != text.data() + 2 * i + 2) {
        Bad(where, member, "not hex digits");
        return;
      }
      out[i] = static_cast<uint8_t>(byte);
    }
  }

  void One(const Member& member, const nlohmann::json& value, uint8_t* out, const std::string& where) {
    if (member.scalar == Scalar::kAid) {
      uint64_t aid = 0;
      const bool empty = value.is_string() && value.get_ref<const std::string&>().empty();
      if (!value.is_string() || (!empty && !records::ParseAid(value.get_ref<const std::string&>(), index_, &aid))) {
        Bad(where, member, "not an asset of the install or 16 hex digits");
      }
      records::StoreAid(out, aid);
      return;
    }
    if (member.scalar == Scalar::kF32) {
      float number = 0.0f;
      if (value.is_number()) {
        number = value.get<float>();
      } else if (!value.is_string() || !records::ParseFloat(value.get_ref<const std::string&>(), &number)) {
        Bad(where, member, "not a number");
      }
      std::memcpy(out, &number, sizeof(number));
      return;
    }
    if (!value.is_number_integer()) {
      Bad(where, member, "not a whole number");
      return;
    }
    const int64_t number = value.get<int64_t>();
    const auto store = [&](auto typed, int64_t low, int64_t high) {
      if (number < low || number > high) {
        Bad(where, member, std::format("{} is out of its range", number));
        return;
      }
      typed = static_cast<decltype(typed)>(number);
      std::memcpy(out, &typed, sizeof(typed));
    };
    switch (member.scalar) {
      case Scalar::kI32: store(int32_t{}, INT32_MIN, INT32_MAX); break;
      case Scalar::kU32: store(uint32_t{}, 0, UINT32_MAX); break;
      case Scalar::kI16: store(int16_t{}, INT16_MIN, INT16_MAX); break;
      case Scalar::kU16: store(uint16_t{}, 0, UINT16_MAX); break;
      case Scalar::kI8: store(int8_t{}, INT8_MIN, INT8_MAX); break;
      case Scalar::kU8: store(uint8_t{}, 0, UINT8_MAX); break;
      default: break;
    }
  }

  const Index& index_;
  uint16_t recordSize_;
  std::vector<std::string> missing_;
  std::string error_;
};

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("kind") || !json["kind"].is_string() || !json.contains("record") || !json["record"].is_object()) {
    *problem = request.file.string() + " is not an objparams asset's json (kind and record)";
    return false;
  }
  const std::string& kindName = json["kind"].get_ref<const std::string&>();
  const Kind* kind = objparams::FindKind(kindName);
  if (kind == nullptr) {
    *problem = std::format("{}: no objparams record is of the class \"{}\"", request.file.string(), kindName);
    return false;
  }
  Placed placed[objparams::kMaxParts];
  size_t parts = 0;
  uint32_t guestSize = 0;
  const size_t size = objparams::Place(*kind, placed, &parts, &guestSize);
  if (parts != kind->parts.size() || size > UINT16_MAX) {
    *problem = std::format("{}: the class \"{}\" has parameters this loader cannot lay out ({} parts, {} bytes)", request.file.string(), kindName, kind->parts.size(), size);
    return false;
  }
  // The parameters are plain data: one cleared block of the record's size, filled part by part and member by member.
  auto* record = static_cast<uint8_t*>(AllocateCleared(size));
  if (record == nullptr) {
    *problem = "out of memory";
    return false;
  }
  RecordFill fill(request.index, static_cast<uint16_t>(size));
  const nlohmann::json& objects = json["record"];
  for (size_t i = 0; i < parts; ++i) {
    const auto found = objects.find(std::string(placed[i].part->JsonName()));
    fill.Part(*placed[i].part, found == objects.end() ? nullptr : &*found, record + placed[i].offset);
  }
  if (!fill.Clean(request.file, kindName, problem)) {
    Free(record);
    return false;
  }
  out.kind = kKindRecords;
  out.data = record;
  out.dataSize = static_cast<uint32_t>(size);
  out.release = nullptr;  // one block from the native allocator
  return true;
}

}  // namespace

extern const Loader kLoaderObjparams;
const Loader kLoaderObjparams{
    .type = "objparams",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
