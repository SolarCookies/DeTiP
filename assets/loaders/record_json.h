#pragma once

// What the loaders of an actor's animation data share (skeleton, animtable, animevents, turningcircle and expression;
// docs/native_install.md 10.4) to fill a native record from an installed json by field name (10.3, "The game reads the
// converted data, not the original format"). A Json reader is pointed at one json object at a time and reads each member
// of the record from the field of that name:
//
//   records::Json fields(request.file);
//   if (!fields.Parse(&document, problem)) return false;
//   fields.Begin(document["entries"][i], std::format("entry {}", i));
//   fields.Read("jointRef", entry.jointRef);                 // a missing field is noted, a wrong value remembered
//   return fields.Give(std::move(record), bytes, out, problem);  // names every missing field, or the first bad value
//
// A member takes a field of its own kind: a float a number (or the string of a non finite float's bits, "0x7fc00000",
// as the converters write one), a whole number one in the member's range, text a string (a char array one that fits with
// its terminating zero), an aid the name of an asset of the install, 16 hex digits, or empty for the zero aid.

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_content.h"
#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"

namespace detip::native::assets::records {

class Json {
 public:
  using json = nlohmann::json;

  explicit Json(const std::filesystem::path& file) : file_(file) {}

  // The installed file read (asset_content.h) and parsed; false with *problem set when it cannot be read or is not a
  // json object.
  bool Parse(json* document, std::string* problem) const {
    const ContentBytes content = ContentRead(file_, problem);
    if (!content) {
      return false;
    }
    *document = json::parse(content.Text(), nullptr, false);
    if (document->is_discarded() || !document->is_object()) {
      *problem = file_.string() + " is not a json object";
      return false;
    }
    return true;
  }

  // The array field of an object (the document's "entries"); null, noted, when it has none.
  const json* List(const json& object, std::string_view name) {
    const auto found = object.is_object() ? object.find(std::string(name)) : object.end();
    if (found == object.end() || !found->is_array()) {
      missing_.push_back(std::format("the list \"{}\"", name));
      return nullptr;
    }
    return &*found;
  }

  // The object the next reads come from, and how a problem names it ("entry 3").
  void Begin(const json& object, std::string where) {
    object_ = &object;
    where_ = std::move(where);
    if (!object.is_object()) {
      Bad("", "an object");
    }
  }

  const json* Find(std::string_view name) const {
    if (object_ == nullptr || !object_->is_object()) {
      return nullptr;
    }
    const auto found = object_->find(std::string(name));
    return found == object_->end() ? nullptr : &*found;
  }

  // The text of a field (the type name an entry is told apart by); empty, noted, when the object lacks it.
  std::string Text(std::string_view name) {
    std::string text;
    Read(name, text);
    return text;
  }

  // ---- Reading a field into a member ----

  void Read(std::string_view name, float& out) {
    if (const json* value = Need(name)) {
      FloatOf(*value, name, out);
    }
  }

  // The elements of a list field of floats (a gait's five radii) into an array of exactly that many.
  template <size_t N>
  void Read(std::string_view name, float (&out)[N]) {
    const json* list = Need(name);
    if (list == nullptr) {
      return;
    }
    if (!list->is_array() || list->size() != N) {
      Bad(name, list, std::format("a list of {} numbers", N));
      return;
    }
    for (size_t i = 0; i < N; ++i) {
      FloatOf((*list)[i], std::format("{}[{}]", name, i), out[i]);
    }
  }

  template <typename T>
    requires(std::is_integral_v<T> || std::is_enum_v<T>)
  void Read(std::string_view name, T& out) {
    if (const json* value = Need(name)) {
      WholeOf(*value, name, out);
    }
  }

  // The elements of a list field of whole numbers (a pip choice's three stats) into an array of exactly that many.
  template <typename T, size_t N>
    requires(std::is_integral_v<T> && !std::is_same_v<T, char>)
  void Read(std::string_view name, T (&out)[N]) {
    const json* list = Need(name);
    if (list == nullptr) {
      return;
    }
    if (!list->is_array() || list->size() != N) {
      Bad(name, list, std::format("a list of {} whole numbers", N));
      return;
    }
    for (size_t i = 0; i < N; ++i) {
      WholeOf((*list)[i], std::format("{}[{}]", name, i), out[i]);
    }
  }

  void Read(std::string_view name, std::string& out) {
    const json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_string()) {
      Bad(name, "text");
      return;
    }
    out = value->get<std::string>();
  }

  // Text into a char array, which must hold it and its terminating zero; the rest of the array is cleared.
  template <size_t N>
  void Read(std::string_view name, char (&out)[N]) {
    std::memset(out, 0, N);
    std::string text;
    const size_t before = missing_.size();
    Read(name, text);
    if (missing_.size() != before) {
      return;
    }
    if (text.size() >= N) {
      Bad(name, std::format("text of at most {} characters", N - 1));
      return;
    }
    std::memcpy(out, text.data(), text.size());
  }

  // An aid into the eight bytes every native module keeps one in: the name of an asset of the install, its 16 hex
  // digits, or empty for the zero aid.
  void Aid(std::string_view name, const Index& index, uint8_t* bytes) {
    std::memset(bytes, 0, kAidBytes);
    const json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    uint64_t aid = 0;
    if (!value->is_string() || (!value->get_ref<const std::string&>().empty() && !ParseAid(value->get_ref<const std::string&>(), index, &aid))) {
      Bad(name, "an asset of the install, 16 hex digits or empty");
      return;
    }
    StoreAid(bytes, aid);
  }

  // Remembers a problem of the file's own (the first one), outside any one field.
  void Refuse(std::string why) {
    if (error_.empty()) {
      error_ = std::move(why);
    }
  }

  // False, with every field the reads did not find named (the first 20 and how many more), or else the first bad value.
  bool Clean(std::string* problem) const {
    if (!missing_.empty()) {
      std::string names;
      for (size_t i = 0; i < missing_.size() && i < 20; ++i) {
        names += std::format("{}{}", i == 0 ? "" : ", ", missing_[i]);
      }
      if (missing_.size() > 20) {
        names += std::format(" and {} more", missing_.size() - 20);
      }
      *problem = std::format("{} lacks {}", file_.string(), names);
      return false;
    }
    if (!error_.empty()) {
      *problem = std::format("{}: {}", file_.string(), error_);
      return false;
    }
    return true;
  }

  // The record given as the asset's data, unless a read found a problem.
  template <typename T>
  bool Give(T&& record, uint32_t bytes, Loaded& out, std::string* problem) const {
    return Clean(problem) && records::Give(std::forward<T>(record), bytes, out, problem);
  }

 private:
  const json* Need(std::string_view name) {
    const json* value = Find(name);
    if (value == nullptr) {
      missing_.push_back(std::format("{} \"{}\"", where_, name));
    }
    return value;
  }

  // A whole number from a value, in the member's range.
  template <typename T>
  void WholeOf(const json& value, std::string_view name, T& out) {
    using Number = std::conditional_t<std::is_enum_v<T>, std::underlying_type<T>, std::type_identity<T>>::type;
    if (!value.is_number_integer()) {
      Bad(name, &value, "a whole number");
      return;
    }
    const int64_t number = value.get<int64_t>();
    if (number < int64_t(std::numeric_limits<Number>::min()) || number > int64_t(std::numeric_limits<Number>::max())) {
      Bad(name, &value, std::format("a whole number from {} to {}", int64_t(std::numeric_limits<Number>::min()), int64_t(std::numeric_limits<Number>::max())));
      return;
    }
    out = static_cast<T>(static_cast<Number>(number));
  }

  // A float from a value: a number, or the string of a non finite float's bits.
  void FloatOf(const json& value, std::string_view name, float& out) {
    if (value.is_number()) {
      out = value.get<float>();
      return;
    }
    if (value.is_string() && value.get_ref<const std::string&>().starts_with("0x") && ParseFloat(value.get_ref<const std::string&>(), &out)) {
      return;
    }
    Bad(name, &value, "a number");
  }

  void Bad(std::string_view name, std::string_view what) { Bad(name, name.empty() ? object_ : Find(name), what); }
  void Bad(std::string_view name, const json* value, std::string_view what) {
    Refuse(std::format("{} \"{}\": {} is not {}", where_, name, value != nullptr ? value->dump() : "nothing", what));
  }

  const std::filesystem::path& file_;
  const json* object_ = nullptr;
  std::string where_;
  std::vector<std::string> missing_;
  std::string error_;
};

}  // namespace detip::native::assets::records
