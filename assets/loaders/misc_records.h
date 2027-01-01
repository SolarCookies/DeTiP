#pragma once

// What the misc loader's kinds share to fill a native record from a misc asset's fields by name (docs/native_install.md
// 10.3 and 10.4, Misc as native records). The loader reads the asset's json into the generic record
// (asset::assetMiscRecord_s, game/asset/asset_misc_types.h); a kind's fill function then reads each member of its
// record from the field of that name through records::Fields:
//
//   records::Fields fields(record, request);
//   cursor::cursorCameraLimits_s limits;
//   fields.Read("distanceMin", limits.distanceMin);          // a missing field is noted, a wrong type remembered
//   for (uint32_t i = 0; i < fields.Count("links"); ++i) fields.Read(fields.Item("links", i, "label"), link.label);
//   return fields.Give(std::move(limits), sizeof(limits), out, problem);  // names every missing field, or the first bad one
//
// A member takes a field of its own width and kind: a float an f32, a 32 bit number a u32 or i32, a 16 bit number a
// u16 or i16, a byte a u8 or i8, text (std::string or a char array) a char field, an aid an aid field, a colour an rgba.
// An array member takes a field of exactly its count, a vector a field of any count. Groups of records are written as
// "<group>[<index>].<field>"; Count gives how many a group has.

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/asset/asset_misc_types.h"

namespace detip::native::assets::records {

using asset::assetMiscField_s;
using asset::assetMiscRecord_s;
using asset::assetMiscType_e;

class Fields {
 public:
  Fields(const assetMiscRecord_s& record, const std::filesystem::path& file) : record_(record), file_(file) {
    for (const assetMiscField_s& field : record.fields) {
      byName_.emplace(field.name, &field);
    }
  }

  const assetMiscRecord_s& Record() const { return record_; }
  bool Has(std::string_view name) const { return byName_.contains(std::string(name)); }

  // The name of a field of a group's record: "<group>[<index>].<field>".
  static std::string Item(std::string_view group, uint32_t index, std::string_view field) { return std::format("{}[{}].{}", group, index, field); }

  // How many records a group has: the records "<group>[0]." on, up to the first index no field names.
  uint32_t Count(std::string_view group) const {
    uint32_t count = 0;
    while (true) {
      const std::string prefix = std::format("{}[{}].", group, count);
      bool found = false;
      for (const assetMiscField_s& field : record_.fields) {
        if (field.name.starts_with(prefix)) {
          found = true;
          break;
        }
      }
      if (!found) {
        return count;
      }
      ++count;
    }
  }

  // ---- Reading a field into a member ----

  void Read(std::string_view name, float& out) { Number(name, &out, 1, Want::kFloat); }
  void Read(std::string_view name, int32_t& out) { Number(name, &out, 1, Want::kWord); }
  void Read(std::string_view name, uint32_t& out) { Number(name, &out, 1, Want::kWord); }
  void Read(std::string_view name, int16_t& out) { Number(name, &out, 1, Want::kHalf); }
  void Read(std::string_view name, uint16_t& out) { Number(name, &out, 1, Want::kHalf); }
  void Read(std::string_view name, int8_t& out) { Number(name, &out, 1, Want::kByte); }
  void Read(std::string_view name, uint8_t& out) { Number(name, &out, 1, Want::kByte); }

  template <typename T, size_t N>
    requires std::is_arithmetic_v<T>
  void Read(std::string_view name, T (&out)[N]) {
    Number(name, out, N, WantOf<T>());
  }

  // A table of N rows of M, from a field of N times M values in row order.
  template <typename T, size_t N, size_t M>
    requires std::is_arithmetic_v<T>
  void Read(std::string_view name, T (&out)[N][M]) {
    Number(name, &out[0][0], N * M, WantOf<T>());
  }

  template <typename T>
    requires std::is_arithmetic_v<T>
  void Read(std::string_view name, std::vector<T>& out) {
    const assetMiscField_s* field = Need(name);
    if (field == nullptr) {
      return;
    }
    out.resize(field->count);
    Number(name, out.data(), field->count, WantOf<T>());
  }

  void Read(std::string_view name, std::string& out) {
    const assetMiscField_s* field = Typed(name, assetMiscType_e::kChar, "text");
    if (field != nullptr) {
      out = field->text;
    }
  }

  // Text into a char array of the console's size: the text NUL filled (a text as long as the array keeps no NUL, as
  // on the console).
  template <size_t N>
  void Text(std::string_view name, char (&out)[N]) {
    std::memset(out, 0, N);
    const assetMiscField_s* field = Typed(name, assetMiscType_e::kChar, "text");
    if (field == nullptr) {
      return;
    }
    if (field->text.size() > N) {
      Refuse(std::format("field \"{}\": its text is longer than {} characters", name, N));
      return;
    }
    std::memcpy(out, field->text.data(), field->text.size());
  }

  // An aid into the eight bytes native modules keep one in; `index` for an array of aids.
  void Aid(std::string_view name, uint8_t* out, uint32_t index = 0) {
    std::memset(out, 0, kAidBytes);
    const assetMiscField_s* field = Typed(name, assetMiscType_e::kAid, "an aid");
    if (field == nullptr) {
      return;
    }
    if (index >= field->count) {
      Refuse(std::format("field \"{}\": it has {} aids, not {}", name, field->count, index + 1));
      return;
    }
    std::memcpy(out, field->aids.data() + size_t(index) * kAidBytes, kAidBytes);
  }

  // A colour as its four bytes, red first.
  void Colour(std::string_view name, uint8_t* out, uint32_t index = 0) {
    std::memset(out, 0, 4);
    const assetMiscField_s* field = Typed(name, assetMiscType_e::kRgba, "a colour");
    if (field == nullptr) {
      return;
    }
    if (index >= field->count) {
      Refuse(std::format("field \"{}\": it has {} colours, not {}", name, field->count, index + 1));
      return;
    }
    const uint32_t word = field->words[index];
    out[0] = static_cast<uint8_t>(word >> 24);
    out[1] = static_cast<uint8_t>(word >> 16);
    out[2] = static_cast<uint8_t>(word >> 8);
    out[3] = static_cast<uint8_t>(word);
  }

  // Bytes kept as they are (a bytes field), into a vector.
  void Bytes(std::string_view name, std::vector<uint8_t>& out) {
    const assetMiscField_s* field = Typed(name, assetMiscType_e::kBytes, "bytes");
    if (field != nullptr) {
      out.assign(field->text.begin(), field->text.end());
    }
  }

  // ---- Problems ----

  // Remembers a problem of the file's own (the first one), outside any one field.
  void Refuse(std::string why) {
    if (error_.empty()) {
      error_ = std::move(why);
    }
  }

  // The record given as the asset's data, unless a field is missing (every missing one named) or a field or Refuse
  // found a problem.
  template <typename T>
  bool Give(T&& made, uint32_t bytes, Loaded& out, std::string* problem) const {
    if (!missing_.empty()) {
      std::string names;
      for (const std::string& name : missing_) {
        names += std::format("{}\"{}\"", names.empty() ? "" : ", ", name);
      }
      *problem = std::format("{} lacks the field{} {} its kind \"{}\" needs", file_.string(), missing_.size() == 1 ? "" : "s", names, record_.kind);
      return false;
    }
    if (!error_.empty()) {
      *problem = std::format("{}: {}", file_.string(), error_);
      return false;
    }
    return records::Give(std::forward<T>(made), bytes, out, problem);
  }

 private:
  enum class Want { kFloat, kWord, kHalf, kByte };

  template <typename T>
  static constexpr Want WantOf() {
    if constexpr (std::is_floating_point_v<T>) {
      return Want::kFloat;
    } else if constexpr (sizeof(T) == 4) {
      return Want::kWord;
    } else if constexpr (sizeof(T) == 2) {
      return Want::kHalf;
    } else {
      static_assert(sizeof(T) == 1, "a record member of another width");
      return Want::kByte;
    }
  }

  // The field of that name; null, noted as missing, when there is none.
  const assetMiscField_s* Need(std::string_view name) {
    const auto found = byName_.find(std::string(name));
    if (found == byName_.end()) {
      missing_.emplace_back(name);
      return nullptr;
    }
    return found->second;
  }

  const assetMiscField_s* Typed(std::string_view name, assetMiscType_e type, std::string_view what) {
    const assetMiscField_s* field = Need(name);
    if (field != nullptr && field->type != type) {
      Refuse(std::format("field \"{}\" is not {}", name, what));
      return nullptr;
    }
    return field;
  }

  static bool Fits(assetMiscType_e type, Want want) {
    switch (want) {
      case Want::kFloat: return type == assetMiscType_e::kF32;
      case Want::kWord: return type == assetMiscType_e::kU32 || type == assetMiscType_e::kI32;
      case Want::kHalf: return type == assetMiscType_e::kU16 || type == assetMiscType_e::kI16;
      case Want::kByte: return type == assetMiscType_e::kU8 || type == assetMiscType_e::kI8;
    }
    return false;
  }

  // `count` numbers of the field into `out`, each at the member's width.
  void Number(std::string_view name, void* out, size_t count, Want want) {
    const assetMiscField_s* field = Need(name);
    if (field == nullptr) {
      return;
    }
    if (!Fits(field->type, want)) {
      Refuse(std::format("field \"{}\" is not of the width and kind its member reads", name));
      return;
    }
    if (field->count != count) {
      Refuse(std::format("field \"{}\" has {} values, its member {}", name, field->count, count));
      return;
    }
    for (size_t i = 0; i < count; ++i) {
      const uint32_t word = field->words[i];
      switch (want) {
        case Want::kFloat:
        case Want::kWord: std::memcpy(static_cast<uint32_t*>(out) + i, &word, 4); break;
        case Want::kHalf: static_cast<uint16_t*>(out)[i] = static_cast<uint16_t>(word); break;
        case Want::kByte: static_cast<uint8_t*>(out)[i] = static_cast<uint8_t>(word); break;
      }
    }
  }

  const assetMiscRecord_s& record_;
  const std::filesystem::path& file_;
  std::unordered_map<std::string, const assetMiscField_s*> byName_;
  std::vector<std::string> missing_;
  std::string error_;
};

}  // namespace detip::native::assets::records
