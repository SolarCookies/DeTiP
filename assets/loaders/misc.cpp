// The misc loader: an asset of the game's catch all type "misc" (asset references, parameters, tables, the romance
// mazes), installed as content/misc/<name>.json by the installer's misc converter (install/converters/misc.cpp,
// docs/native_install.md 2.4 and 10.4), given to the game as the native record of its kind.
//
// The json names the asset's kind and lists its fields, each with its name, type and value:
//
//   {"asset": "aid_misc_...", "aid": "14199b5e9f96b6c7", "kind": "cursor camera limits", "size": 40,
//    "fields": [{"name": "distanceMin", "type": "f32", "value": 120.0}, ...]}
//
// The loader reads every field into the generic record (asset::assetMiscRecord_s, game/asset/asset_misc_types.h), each
// value as its type says:
//
//   u8 i8 u16 i16 u32 i32   a whole number in the type's range
//   f32                     a number, or the bits of a value that is not a finite number as "0x7fc00000"
//   rgba                    "#RRGGBBAA"
//   aid                     an asset's name (its aid from the install's index) or 16 hex digits
//   char[N]                 text of at most N characters
//   bytes[N]                N bytes as hex
//   type[N]                 N of them, a json array (char and bytes excepted)
//
// then hands it to the fill function of its kind (the tables of loaders/misc/, one file a module family), which builds
// the kind's own record by field name, the record the game's readers cast assetManOpen's pointer to. An asset of a kind
// with no fill function (the ones the converter types by their data alone, whose readers are not native yet) is given
// as the generic record itself.

#include <charconv>
#include <format>
#include <mutex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "assets/loaders/misc/misc_kinds.h"
#include "game/asset/asset_misc_types.h"
#include "platform/platform_log.h"

namespace detip::native::assets {

namespace {

using asset::assetMiscField_s;
using asset::assetMiscRecord_s;
using asset::assetMiscType_e;

struct TypeName {
  std::string_view name;
  assetMiscType_e type;
};

constexpr TypeName kTypeNames[] = {
    {"u8", assetMiscType_e::kU8},   {"i8", assetMiscType_e::kI8},   {"u16", assetMiscType_e::kU16},   {"i16", assetMiscType_e::kI16},
    {"u32", assetMiscType_e::kU32}, {"i32", assetMiscType_e::kI32}, {"f32", assetMiscType_e::kF32},   {"rgba", assetMiscType_e::kRgba},
    {"aid", assetMiscType_e::kAid}, {"char", assetMiscType_e::kChar}, {"bytes", assetMiscType_e::kBytes},
};

// A field's type text ("f32", "u8[3]", "char[128]") into the field's type, array flag and count.
bool ParseType(std::string_view text, assetMiscField_s& field) {
  const size_t open = text.find('[');
  const std::string_view base = text.substr(0, open);
  bool known = false;
  for (const TypeName& type : kTypeNames) {
    if (type.name == base) {
      field.type = type.type;
      known = true;
    }
  }
  if (!known) {
    return false;
  }
  if (open == std::string_view::npos) {
    field.array = false;
    field.count = 1;
    return field.type != assetMiscType_e::kChar && field.type != assetMiscType_e::kBytes;
  }
  if (text.back() != ']') {
    return false;
  }
  field.array = true;
  const std::string_view digits = text.substr(open + 1, text.size() - open - 2);
  const auto result = std::from_chars(digits.data(), digits.data() + digits.size(), field.count);
  return result.ec == std::errc{} && result.ptr == digits.data() + digits.size();
}

int HexDigit(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return c - 'a' + 10;
  }
  if (c >= 'A' && c <= 'F') {
    return c - 'A' + 10;
  }
  return -1;
}

// Hex digits into bytes appended to `out`; false unless the text is exactly two digits a byte.
bool FromHex(std::string_view text, size_t bytes, std::string& out) {
  if (text.size() != bytes * 2) {
    return false;
  }
  for (size_t i = 0; i < bytes; ++i) {
    const int high = HexDigit(text[2 * i]);
    const int low = HexDigit(text[2 * i + 1]);
    if (high < 0 || low < 0) {
      return false;
    }
    out.push_back(static_cast<char>(high * 16 + low));
  }
  return true;
}

// The range a whole number of the type may take (a word read as unsigned may be written above INT32_MAX).
bool InRange(assetMiscType_e type, int64_t value) {
  switch (type) {
    case assetMiscType_e::kU8: return value >= 0 && value <= 0xFF;
    case assetMiscType_e::kI8: return value >= -0x80 && value <= 0x7F;
    case assetMiscType_e::kU16: return value >= 0 && value <= 0xFFFF;
    case assetMiscType_e::kI16: return value >= -0x8000 && value <= 0x7FFF;
    default: return value >= INT32_MIN && value <= int64_t{UINT32_MAX};
  }
}

// One value of a number, colour or aid field appended to the field.
bool AddValue(const nlohmann::json& value, const Index& index, assetMiscField_s& field) {
  switch (field.type) {
    case assetMiscType_e::kF32: {
      float number = 0.0f;
      if (value.is_string()) {
        const std::string& text = value.get_ref<const std::string&>();
        if (!text.starts_with("0x") || !records::ParseFloat(text, &number)) {
          return false;
        }
      } else if (value.is_number()) {
        number = static_cast<float>(value.get<double>());
      } else {
        return false;
      }
      field.words.push_back(std::bit_cast<uint32_t>(number));
      return true;
    }
    case assetMiscType_e::kRgba: {
      std::string bytes;
      if (!value.is_string() || value.get_ref<const std::string&>().size() != 9 || value.get_ref<const std::string&>()[0] != '#' || !FromHex(std::string_view(value.get_ref<const std::string&>()).substr(1), 4, bytes)) {
        return false;
      }
      field.words.push_back((uint32_t(uint8_t(bytes[0])) << 24) | (uint32_t(uint8_t(bytes[1])) << 16) | (uint32_t(uint8_t(bytes[2])) << 8) | uint8_t(bytes[3]));
      return true;
    }
    case assetMiscType_e::kAid: {
      uint64_t aid = 0;
      if (!value.is_string() || !records::ParseAid(value.get_ref<const std::string&>(), index, &aid)) {
        return false;
      }
      const size_t at = field.aids.size();
      field.aids.resize(at + asset::kAssetMiscAidBytes);
      records::StoreAid(field.aids.data() + at, aid);
      field.aidNames.push_back(value.get<std::string>());
      return true;
    }
    default: {
      if (!value.is_number_integer()) {
        return false;
      }
      const int64_t number = value.get<int64_t>();
      if (!InRange(field.type, number)) {
        return false;
      }
      field.words.push_back(static_cast<uint32_t>(number));
      return true;
    }
  }
}

// A field's value into the field. False with *problem when it does not fit its type.
bool ReadValue(const nlohmann::json& value, const Index& index, assetMiscField_s& field, std::string* problem) {
  if (field.type == assetMiscType_e::kChar) {
    if (!value.is_string() || value.get_ref<const std::string&>().size() > field.count) {
      *problem = std::format("its value is not a text of at most {} characters", field.count);
      return false;
    }
    field.text = value.get<std::string>();
    return true;
  }
  if (field.type == assetMiscType_e::kBytes) {
    if (!value.is_string() || !FromHex(value.get_ref<const std::string&>(), field.count, field.text)) {
      *problem = std::format("its value is not {} bytes of hex", field.count);
      return false;
    }
    return true;
  }
  if (!field.array) {
    if (!AddValue(value, index, field)) {
      *problem = "its value does not fit its type (or names an asset the install does not have)";
      return false;
    }
    return true;
  }
  if (!value.is_array() || value.size() != field.count) {
    *problem = std::format("its value is not an array of {}", field.count);
    return false;
  }
  for (uint32_t i = 0; i < field.count; ++i) {
    if (!AddValue(value[i], index, field)) {
      *problem = std::format("its value {} does not fit its type (or names an asset the install does not have)", i);
      return false;
    }
  }
  return true;
}

// The json into the generic record.
bool ReadRecord(const LoadRequest& request, assetMiscRecord_s& record, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("kind") || !json["kind"].is_string() || !json.contains("fields") || !json["fields"].is_array()) {
    *problem = request.file.string() + " is not a misc asset's json (kind and fields)";
    return false;
  }
  record.kind = json["kind"].get<std::string>();
  record.size = json.contains("size") && json["size"].is_number_unsigned() ? json["size"].get<uint32_t>() : 0u;
  const nlohmann::json& fields = json["fields"];
  record.fields.resize(fields.size());
  for (size_t i = 0; i < fields.size(); ++i) {
    const nlohmann::json& source = fields[i];
    assetMiscField_s& field = record.fields[i];
    if (!source.is_object() || !source.contains("name") || !source["name"].is_string() || !source.contains("type") || !source["type"].is_string() || !source.contains("value")) {
      *problem = std::format("{}: field {} lacks its name, type or value", request.file.string(), i);
      return false;
    }
    field.name = source["name"].get<std::string>();
    if (!ParseType(source["type"].get_ref<const std::string&>(), field)) {
      *problem = std::format("{}: field \"{}\" has no type this loader knows", request.file.string(), field.name);
      return false;
    }
    std::string why;
    if (!ReadValue(source["value"], request.index, field, &why)) {
      *problem = std::format("{}: field \"{}\": {}", request.file.string(), field.name, why);
      return false;
    }
  }
  return true;
}

// The bytes the generic record holds, for the asset system's count.
uint32_t BytesOf(const assetMiscRecord_s& record) {
  size_t bytes = sizeof(record);
  for (const assetMiscField_s& field : record.fields) {
    bytes += sizeof(field) + field.name.size() + field.words.size() * 4 + field.aids.size() + field.text.size();
  }
  return static_cast<uint32_t>(bytes);
}

// Logs, once a run for each asset, that a misc asset of no named kind was loaded as the generic record.
void NoteGeneric(const std::string& name) {
  static std::mutex mutex;
  static std::set<std::string> noted;
  const std::lock_guard lock(mutex);
  if (noted.insert(name).second) {
    platform::LogInfo("misc: {} has no kind of its own and is given as the generic record", name);
  }
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  assetMiscRecord_s record;
  if (!ReadRecord(request, record, problem)) {
    return false;
  }
  if (const misc::MiscKind* kind = misc::FindMiscKind(record.kind)) {
    records::Fields fields(record, request.file);
    return kind->fill(fields, request, out, problem);
  }
  // A kind no table names is given as the generic record, whose first word is part of a pointer: a reader that casts
  // the asset's pointer to the guest's layout reads garbage (every plant's catalyst mask did, docs/native_uninitialised.md).
  // Each such asset a run loads is logged once, so one read that way can be found and given a kind.
  NoteGeneric(request.file.stem().string());
  const uint32_t bytes = BytesOf(record);
  return records::Give(std::move(record), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderMisc;
const Loader kLoaderMisc{
    .type = "misc",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
