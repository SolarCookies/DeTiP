// The fontcacheabc loader: a font cache ABC metrics file (aid_fontcacheabc_pinata_<language>), installed as
// content/fontcacheabc/<name>.json by the installer's fontcacheabc converter
// (install/converters/fontcacheabc.cpp, docs/native_install.md 10.4), given as the native record
// fontcache::fontcacheAbcFile_s (game/fontcache/fontcache_files_types.h): the head's bytes and an ABCInfo for every
// character from 1 to 65535 (the characters the json does not list are all zero, as in the file).
//
// The json's fields: version, unknown01, cFontHeight, ucBitPerPixel, ucXuiPointHeight, and "characters", each {"char",
// "dwOffset", "cIndex", "cA", "cB", "cC"}. A missing field is refused by name, a character outside 1 to 65535 or a
// value outside its member's range naming it.

#include <format>
#include <iterator>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/fontcache/fontcache_files_types.h"

namespace detip::native::assets {

namespace {

using fontcache::fontcacheAbcFile_s;

// A whole number of the json in [low, high].
bool Whole(const nlohmann::json& object, const char* field, int64_t low, int64_t high, int64_t* value) {
  if (!object.is_object() || !object.contains(field) || !object[field].is_number_integer()) return false;
  *value = object[field].get<int64_t>();
  return *value >= low && *value <= high;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  const auto refuse = [&](std::string why) {
    *problem = request.file.string() + ": " + why;
    return false;
  };
  if (json.is_discarded() || !json.is_object() || !json.contains("characters") || !json["characters"].is_array()) return refuse("lacks the field \"characters\" an ABC file needs");

  fontcacheAbcFile_s file;
  uint8_t* head[] = {&file.version, &file.unknown01, &file.cFontHeight, &file.ucBitPerPixel, &file.ucXuiPointHeight};
  const char* names[] = {"version", "unknown01", "cFontHeight", "ucBitPerPixel", "ucXuiPointHeight"};
  for (size_t i = 0; i < std::size(head); ++i) {
    int64_t value = 0;
    if (!Whole(json, names[i], 0, 0xFF, &value)) return refuse(std::format("lacks the byte \"{}\"", names[i]));
    *head[i] = static_cast<uint8_t>(value);
  }
  file.characters.assign(fontcacheAbcFile_s::kCharacters, {});
  for (const nlohmann::json& entry : json["characters"]) {
    int64_t ch = 0, offset = 0, index = 0, a = 0, b = 0, c = 0;
    if (!Whole(entry, "char", 1, fontcacheAbcFile_s::kCharacters, &ch)) return refuse("a character lacks a \"char\" from 1 to 65535");
    if (!Whole(entry, "dwOffset", 0, 0xFFFFFFFFll, &offset) || !Whole(entry, "cIndex", 0, 0xFF, &index) || !Whole(entry, "cA", -128, 127, &a) || !Whole(entry, "cB", -128, 127, &b) || !Whole(entry, "cC", -128, 127, &c)) return refuse(std::format("character {} lacks one of dwOffset, cIndex, cA, cB, cC in its range", ch));
    fontcache::ABCInfo& info = file.characters[static_cast<size_t>(ch - 1)];
    info.dwOffset = static_cast<uint32_t>(offset);
    info.cIndex = static_cast<uint8_t>(index);
    info.cA = static_cast<int8_t>(a);
    info.cB = static_cast<int8_t>(b);
    info.cC = static_cast<int8_t>(c);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(file)) + records::BytesOf(file.characters);
  return records::Give(std::move(file), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderFontcacheabc;
const Loader kLoaderFontcacheabc{
    .type = "fontcacheabc",
    .load = Load,
};

}  // namespace detip::native::assets
