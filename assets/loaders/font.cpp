// The font loader: a bitmap font (aid_font_<name>), installed as content/font/<name>.json (and its texture as
// content/font/<texture>.dds) by the installer's font converter (install/converters/font.cpp,
// docs/native_install.md 10.4), given to the game as the native record db::dbFont_s (game/db/db_types.h): the header
// by the beta PDB's names, a glyph per character and the glyphs' places in the texture. No code of the retail game
// reads one (the localisation tools' fonts); the texture is named, not uploaded.
//
// The json's fields: "header" (every dbFontHeader_s member by name), "texture" (the texture asset's name),
// "initialLookupTable" (each {"char", "glyph"}, the characters that have a glyph) and "lookupTable" (each {"minU",
// "minV", "maxU", "maxV"}, totalGlyphs of them). A missing field is refused by name; a character outside
// minUnicodeVal to maxUnicodeVal or a glyph past totalGlyphs is refused naming it.

#include <format>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/db/db_types.h"

namespace detip::native::assets {

namespace {

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  const auto lacks = [&](std::string_view field) {
    *problem = std::format("{} lacks the field \"{}\" a font needs", request.file.string(), field);
    return false;
  };
  if (json.is_discarded() || !json.is_object()) return lacks("header");
  for (const char* field : {"header", "texture", "initialLookupTable", "lookupTable"}) {
    if (!json.contains(field)) return lacks(field);
  }

  db::dbFont_s font;
  const nlohmann::json& header = json["header"];
  const auto word = [&](const char* name, int32_t& value) {
    if (!header.is_object() || !header.contains(name) || !header[name].is_number_integer()) return lacks(std::string("header.") + name);
    value = header[name].get<int32_t>();
    return true;
  };
  const auto number = [&](const char* name, float& value) {
    if (!header.is_object() || !header.contains(name) || !header[name].is_number()) return lacks(std::string("header.") + name);
    value = header[name].get<float>();
    return true;
  };
  db::dbFontHeader_s& h = font.header;
  if (!word("minUnicodeVal", h.minUnicodeVal) || !word("maxUnicodeVal", h.maxUnicodeVal) || !word("numberOfFrames", h.numberOfFrames) || !number("textureHeight", h.textureHeight) || !number("glyphHeights", h.glyphHeights) || !word("totalGlyphs", h.totalGlyphs) || !word("totalGlyphsRange", h.totalGlyphsRange) || !word("bitsPerInitalLookUpTableEntry", h.bitsPerInitalLookUpTableEntry) || !word("bitsForInitalLookUpTable", h.bitsForInitalLookUpTable) || !word("bytesForInitalLookUpTable", h.bytesForInitalLookUpTable)) return false;
  if (!json["texture"].is_string()) return lacks("texture");
  font.texture = json["texture"].get<std::string>();
  if (h.totalGlyphsRange < 0 || h.totalGlyphs < 0 || h.maxUnicodeVal - h.minUnicodeVal + 1 < h.totalGlyphsRange) {
    *problem = std::format("{}: its header's ranges do not fit together", request.file.string());
    return false;
  }

  font.initialLookupTable.assign(static_cast<size_t>(h.totalGlyphsRange), 0u);
  for (const nlohmann::json& entry : json["initialLookupTable"]) {
    if (!entry.is_object() || !entry.contains("char") || !entry.contains("glyph") || !entry["char"].is_number_integer() || !entry["glyph"].is_number_integer()) return lacks("initialLookupTable[].char and glyph");
    const int64_t ch = entry["char"].get<int64_t>();
    const int64_t glyph = entry["glyph"].get<int64_t>();
    if (ch < h.minUnicodeVal || ch - h.minUnicodeVal >= h.totalGlyphsRange || glyph < 0 || glyph >= h.totalGlyphs) {
      *problem = std::format("{}: character {} (glyph {}) is outside the font", request.file.string(), ch, glyph);
      return false;
    }
    font.initialLookupTable[static_cast<size_t>(ch - h.minUnicodeVal)] = static_cast<uint32_t>(glyph);
  }
  for (const nlohmann::json& entry : json["lookupTable"]) {
    db::dbFontLookup_s& lookup = font.lookupTable.emplace_back();
    float* fields[] = {&lookup.minU, &lookup.minV, &lookup.maxU, &lookup.maxV};
    const char* names[] = {"minU", "minV", "maxU", "maxV"};
    for (size_t f = 0; f < 4; ++f) {
      if (!entry.is_object() || !entry.contains(names[f]) || !entry[names[f]].is_number()) return lacks(std::string("lookupTable[].") + names[f]);
      *fields[f] = entry[names[f]].get<float>();
    }
  }
  if (font.lookupTable.size() != static_cast<size_t>(h.totalGlyphs)) {
    *problem = std::format("{}: {} glyphs in its lookupTable, its header says {}", request.file.string(), font.lookupTable.size(), h.totalGlyphs);
    return false;
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(font)) + records::BytesOf(font.initialLookupTable) + records::BytesOf(font.lookupTable);
  return records::Give(std::move(font), bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderFont;
const Loader kLoaderFont{
    .type = "font",
    .load = Load,
};

}  // namespace detip::native::assets
