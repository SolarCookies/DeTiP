#pragma once

// What the converters of an actor's animation data share (skeleton, animtable, animevents, turningcircle and
// expression; docs/native_install.md 10.4): a record of the pack described as its fields, each a name from the beta
// PDB, a type and an offset, written to json by name in the order given. Every byte of a record no field covers must be
// zero, so a converter that writes a record this way leaves nothing of the asset behind (RestZero).
//
//   constexpr fields::Field kLookAtRange[] = {{"head", Scalar::kI32, 8}, {"invertLookAt", Scalar::kI32, 12}, ...};
//   fields::Json entry = {{"type", "LookAtRange"}};
//   if (!fields::Write(kLookAtRange, record, work.aid_names, entry, &why) || !fields::RestZero(kLookAtRange, record, 8, &why)) ...
//
// Values are written as their readers read them: words signed or unsigned as the field says, a float as the shortest
// decimal that reads back to the same float (one that is not a finite number as the string of its bits, "0x7fc00000"),
// an aid as its asset's name (16 hex digits for an aid no asset of the index has, empty for the zero aid), text up to
// its terminating zero (the bytes after it must be zero too).

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/asset_reader.h"
#include "install/converters/converter.h"

namespace detip::install::fields {

using Json = nlohmann::ordered_json;

enum class Scalar { kU8, kI8, kU16, kI16, kU32, kI32, kF32, kAid, kText };

// One field of a record: its name, its type, its offset in the record, and for text its bytes (the char array's size).
struct Field {
  std::string_view name;
  Scalar scalar;
  uint32_t at;
  uint32_t bytes = 0;
};

inline uint32_t FieldBytes(const Field& field) {
  switch (field.scalar) {
    case Scalar::kU8:
    case Scalar::kI8: return 1;
    case Scalar::kU16:
    case Scalar::kI16: return 2;
    case Scalar::kU32:
    case Scalar::kI32:
    case Scalar::kF32: return 4;
    case Scalar::kAid: return 8;
    case Scalar::kText: return field.bytes;
  }
  return 0;
}

inline uint64_t LoadBigU64(const uint8_t* p) { return (uint64_t(LoadBigU32(p)) << 32) | LoadBigU32(p + 4); }

// An f32 as json: the shortest decimal that reads back to the same float, or a value that is not a finite number as
// the string of its bits.
inline Json FloatJson(uint32_t bits) {
  const float value = std::bit_cast<float>(bits);
  if (!std::isfinite(value)) return std::format("0x{:08x}", bits);
  char text[32];
  const auto end = std::to_chars(text, text + sizeof(text), value).ptr;
  return std::strtod(std::string(text, end).c_str(), nullptr);
}

// An aid as json: its asset's name, 16 hex digits for an aid no asset of the index has, empty for the zero aid.
inline std::string AidJson(uint64_t aid, const AidNames& aids) {
  if (aid == 0) return {};
  const auto found = aids.find(aid);
  return found != aids.end() ? found->second : std::format("{:016x}", aid);
}

// Text of a char array: the bytes up to its terminating zero, which must be printable, with only zeros after it. False
// for anything else (a full array without its zero, bytes after the end, control bytes).
inline bool TextOf(std::span<const uint8_t> bytes, std::string* text) {
  const auto end = std::find(bytes.begin(), bytes.end(), uint8_t(0));
  if (end == bytes.end() || !std::all_of(end, bytes.end(), [](uint8_t b) { return b == 0; }) || !std::all_of(bytes.begin(), end, [](uint8_t b) { return b >= 0x20 && b < 0x7F; })) return false;
  text->assign(bytes.begin(), end);
  return true;
}

// One field's value as json; false with *why set when its bytes are not what its type holds.
inline bool FieldJson(const Field& field, std::span<const uint8_t> record, const AidNames& aids, Json& out, std::string* why) {
  if (uint64_t(field.at) + FieldBytes(field) > record.size()) {
    *why = std::format("{} at +{} runs past the record's {} bytes", field.name, field.at, record.size());
    return false;
  }
  const uint8_t* p = record.data() + field.at;
  switch (field.scalar) {
    case Scalar::kU8: out = p[0]; return true;
    case Scalar::kI8: out = int8_t(p[0]); return true;
    case Scalar::kU16: out = LoadBigU16(p); return true;
    case Scalar::kI16: out = int16_t(LoadBigU16(p)); return true;
    case Scalar::kU32: out = LoadBigU32(p); return true;
    case Scalar::kI32: out = int32_t(LoadBigU32(p)); return true;
    case Scalar::kF32: out = FloatJson(LoadBigU32(p)); return true;
    case Scalar::kAid: out = AidJson(LoadBigU64(p), aids); return true;
    case Scalar::kText: {
      std::string text;
      if (!TextOf(record.subspan(field.at, field.bytes), &text)) {
        *why = std::format("{}: its {} bytes are not text ended in zeros", field.name, field.bytes);
        return false;
      }
      out = std::move(text);
      return true;
    }
  }
  return false;
}

// Every field of a record into object, by name, in the order given.
inline bool Write(std::span<const Field> fields, std::span<const uint8_t> record, const AidNames& aids, Json& object, std::string* why) {
  for (const Field& field : fields) {
    Json value;
    if (!FieldJson(field, record, aids, value, why)) return false;
    object[std::string(field.name)] = std::move(value);
  }
  return true;
}

// A record's fields as json, each field whose name is a path ("animSettings.cycleDurationScale", a member of a nested
// structure) written into the nested object its path names.
inline Json Nested(const Json& flat) {
  Json out = Json::object();
  for (const auto& [path, value] : flat.items()) {
    Json* node = &out;
    std::string_view rest = path;
    for (size_t dot = rest.find('.'); dot != std::string_view::npos; dot = rest.find('.')) {
      node = &(*node)[std::string(rest.substr(0, dot))];
      rest.remove_prefix(dot + 1);
    }
    (*node)[std::string(rest)] = value;
  }
  return out;
}

// False, with *why naming the first, when a byte of the record from `from` on that no field covers is not zero.
inline bool RestZero(std::span<const Field> fields, std::span<const uint8_t> record, uint32_t from, std::string* why) {
  std::vector<bool> covered(record.size(), false);
  for (const Field& field : fields) {
    for (uint32_t i = 0; i < FieldBytes(field) && field.at + i < record.size(); ++i) covered[field.at + i] = true;
  }
  for (size_t i = from; i < record.size(); ++i) {
    if (!covered[i] && record[i] != 0) {
      *why = std::format("its byte at +{} is 0x{:02x}, which no field holds", i, record[i]);
      return false;
    }
  }
  return true;
}

// A list of a document: its name and its records.
struct List {
  std::string_view name;
  const std::vector<Json>& records;
};

// A json document of an asset's records, one record a line: {"asset": ..., "aid": ..., <head>, "<list>": [ ... ], ...}.
inline std::vector<uint8_t> Document(const CaffOwner& owner, const Json& head, std::initializer_list<List> lists) {
  std::string text = std::format("{{\n \"asset\": {},\n \"aid\": {}", Json(owner.name).dump(), Json(owner.aid).dump());
  for (const auto& [key, value] : head.items()) text += std::format(",\n {}: {}", Json(key).dump(), value.dump());
  for (const List& list : lists) {
    text += std::format(",\n {}: [", Json(list.name).dump());
    for (size_t i = 0; i < list.records.size(); ++i) text += std::format("{}\n  {}", i == 0 ? "" : ",", list.records[i].dump());
    text += list.records.empty() ? "]" : "\n ]";
  }
  text += "\n}\n";
  return std::vector<uint8_t>(text.begin(), text.end());
}

}  // namespace detip::install::fields
