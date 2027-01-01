// The statspinata loader: a stats asset (a species', helper's, item's or garden object's stats), installed as
// content/statspinata/<name>.json by the installer's statspinata converter (install/converters/statspinata.cpp,
// docs/native_install.md 2.4 and 10.4), given to the game as the native record of its kind (game/stats/stats_types.h),
// which the stats manager hands out by pinata tag (meLoadStats) and the game's readers read by member.
//
// The json names the asset's kind and gives its record nested as the record nests:
//
//   {"asset": "aid_statspinata_pinata_avatar_zztrap_1", "aid": "52c06de411e1277c", "kind": "avatar_zztrap",
//    "record": {"avatarCommon": {"common": {"ownTag": 1933, "name": "home", ...}, "assetFilters": {...}, ...},
//               "wibbleTime": 1.5, "wobbleTime": 8.0},
//    "unnamed": {"+0x338": "0000...", ...}}
//
// The kind picks the record (stats::FindStatsKind); every member its part lists (game/stats/stats_members.h) is read
// from the json by its path, at its own width: f32 a number (or the bits of a value that is not a finite number as
// "0x7fc00000"), the whole numbers in their range, char text of at most the member's count, an aid the name of an
// asset of the install (16 hex digits for one none has, empty for none), a member of a count above one a json array of
// that many. A json lacking members is refused naming every one it lacks; a value its member cannot hold is refused
// naming it. "unnamed" holds the runs of big endian bytes no member of the converter covers, by their place in the
// console's asset. A number its part marks as unnamed is taken from there when the record does not name it, and stays 0
// when neither gives it (the json of a mod); nothing else of the runs is read.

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
#include "core/native_alloc.h"
#include "game/stats/stats_members.h"

namespace detip::native::assets {

namespace {

using stats::StatsBase;
using stats::StatsMember;
using stats::StatsPart;
using stats::StatsScalar_e;

// Fills a record from its json object, member by member and base by base, noting every member it lacks and the first
// value that does not fit.
class RecordFill {
 public:
  // `unnamed` is the json's object of unnamed runs, or null.
  RecordFill(const Index& index, const nlohmann::json* unnamed) : index_(index), unnamed_(unnamed) {}

  void Part(const StatsPart& part, const nlohmann::json& object, uint8_t* record, const std::string& where) {
    for (const StatsBase& base : part.bases) {
      const nlohmann::json* inner = Find(object, base.member);
      if (inner == nullptr || !inner->is_object()) {
        missing_.push_back(where + std::string(base.member));
        continue;
      }
      Part(*base.part, *inner, record + base.offset, where + std::string(base.member) + ".");
    }
    for (const StatsMember& member : part.members) {
      const nlohmann::json* value = Find(object, member.path);
      if (value == nullptr) {
        if (member.unnamed) {
          Unnamed(member, record + member.offset);
        } else {
          missing_.push_back(where + std::string(member.path));
        }
        continue;
      }
      Member(member, *value, record + member.offset, where);
    }
  }

  // False with *problem naming every member the json lacks, or the first value that does not fit.
  bool Clean(const std::filesystem::path& file, std::string_view kind, std::string* problem) const {
    if (!missing_.empty()) {
      std::string names;
      for (const std::string& name : missing_) {
        names += std::format("{}\"{}\"", names.empty() ? "" : ", ", name);
      }
      *problem = std::format("{} lacks the member{} {} its kind \"{}\" needs", file.string(), missing_.size() == 1 ? "" : "s", names, kind);
      return false;
    }
    if (!error_.empty()) {
      *problem = std::format("{}: {}", file.string(), error_);
      return false;
    }
    return true;
  }

 private:
  // The json value at a member's path ("attributes.wait.minTime", "mateDataSpecials[0].partnerTag"), or null.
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

  // A number of the unnamed runs ({"+0x64c": "00000000..."}), its big endian bytes turned to this machine's order. Left
  // as it is when no run holds all of it.
  void Unnamed(const StatsMember& member, uint8_t* out) const {
    if (unnamed_ == nullptr || !unnamed_->is_object()) {
      return;
    }
    const size_t width = Width(member.scalar);
    for (const auto& [place, run] : unnamed_->items()) {
      uint32_t start = 0;
      if (!place.starts_with(kRunPrefix) || !Hex(std::string_view(place).substr(kRunPrefix.size()), &start) || !run.is_string()) {
        continue;
      }
      const std::string& text = run.get_ref<const std::string&>();
      if (member.guest < start || (member.guest - start + width) * 2 > text.size()) {
        continue;
      }
      for (size_t i = 0; i < width; ++i) {
        uint32_t byte = 0;
        if (!Hex(std::string_view(text).substr((member.guest - start + i) * 2, 2), &byte)) {
          return;
        }
        out[width - 1 - i] = static_cast<uint8_t>(byte);
      }
      return;
    }
  }

  static bool Hex(std::string_view text, uint32_t* value) {
    const char* const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, *value, 16);
    return error == std::errc() && stop == end;
  }

  void Bad(const std::string& where, const StatsMember& member, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("member \"{}{}\": {}", where, member.path, why);
    }
  }

  void Member(const StatsMember& member, const nlohmann::json& value, uint8_t* out, const std::string& where) {
    if (member.scalar == StatsScalar_e::kChar) {
      if (!value.is_string() || value.get_ref<const std::string&>().size() > member.count) {
        Bad(where, member, std::format("not text of at most {} characters", member.count));
        return;
      }
      const std::string& text = value.get_ref<const std::string&>();
      std::memset(out, 0, member.count);
      std::memcpy(out, text.data(), text.size());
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
      One(member, value[i], out + i * Width(member.scalar), where);
    }
  }

  static size_t Width(StatsScalar_e scalar) {
    switch (scalar) {
      case StatsScalar_e::kI16:
      case StatsScalar_e::kU16: return 2;
      case StatsScalar_e::kI8:
      case StatsScalar_e::kU8:
      case StatsScalar_e::kChar: return 1;
      case StatsScalar_e::kAid: return records::kAidBytes;
      default: return 4;
    }
  }

  void One(const StatsMember& member, const nlohmann::json& value, uint8_t* out, const std::string& where) {
    if (member.scalar == StatsScalar_e::kAid) {
      uint64_t aid = 0;
      const bool empty = value.is_string() && value.get_ref<const std::string&>().empty();
      if (!value.is_string() || (!empty && !records::ParseAid(value.get_ref<const std::string&>(), index_, &aid))) {
        Bad(where, member, "not an asset of the install or 16 hex digits");
      }
      records::StoreAid(out, aid);
      return;
    }
    if (member.scalar == StatsScalar_e::kF32) {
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
      case StatsScalar_e::kI32: store(int32_t{}, INT32_MIN, INT32_MAX); break;
      case StatsScalar_e::kU32: store(uint32_t{}, 0, UINT32_MAX); break;
      case StatsScalar_e::kI16: store(int16_t{}, INT16_MIN, INT16_MAX); break;
      case StatsScalar_e::kU16: store(uint16_t{}, 0, UINT16_MAX); break;
      case StatsScalar_e::kI8: store(int8_t{}, INT8_MIN, INT8_MAX); break;
      case StatsScalar_e::kU8: store(uint8_t{}, 0, UINT8_MAX); break;
      default: break;
    }
  }

  static constexpr std::string_view kRunPrefix = "+0x";

  const Index& index_;
  const nlohmann::json* unnamed_;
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
    *problem = request.file.string() + " is not a stats asset's json (kind and record)";
    return false;
  }
  const std::string& kindName = json["kind"].get_ref<const std::string&>();
  const stats::StatsKind* kind = stats::FindStatsKind(kindName);
  if (kind == nullptr) {
    *problem = std::format("{}: no stats record is of the kind \"{}\"", request.file.string(), kindName);
    return false;
  }
  // The records are plain data: one cleared block of the record's size, filled member by member.
  auto* record = static_cast<uint8_t*>(AllocateCleared(kind->part->size));
  if (record == nullptr) {
    *problem = "out of memory";
    return false;
  }
  const auto unnamed = json.find("unnamed");
  RecordFill fill(request.index, unnamed != json.end() ? &*unnamed : nullptr);
  fill.Part(*kind->part, json["record"], record, "");
  if (!fill.Clean(request.file, kindName, problem)) {
    Free(record);
    return false;
  }
  out.kind = kKindRecords;
  out.data = record;
  out.dataSize = static_cast<uint32_t>(kind->part->size);
  out.release = nullptr;  // one block from the native allocator
  return true;
}

}  // namespace

extern const Loader kLoaderStatspinata;
const Loader kLoaderStatspinata{
    .type = "statspinata",
    .load = Load,
    // Not reusable (docs/native_assets.md, Implementation): the stats manager writes the tag it opened the record for
    // into it (meLoadStats, statsCommon_s::ownTag and hasAStarOccupancy) and never puts it back.
};

}  // namespace detip::native::assets
