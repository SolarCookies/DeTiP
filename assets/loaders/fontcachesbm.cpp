// The fontcachesbm loader: a font cache strike (aid_fontcachesbm_pinata_<language>), given as the native record
// fontcache::fontcacheSbmFile_s (game/fontcache/fontcache_files_types.h), which the native font cache draws glyphs from
// (game/fontcache/fontcache_face.cpp). Two installed forms are read:
//
// * The TrueType font the installer's fontcachesbm converter (version 2) traced from the strike bitmap file
//   (install/converters/fontcachesbm.cpp, content/fontcachesbm/<name>.ttf, docs/native_fonts.md): its bytes, as
//   the record's `font`. Only the table directory is checked here (the version 1.0 tag and sixteen bytes a table);
//   stb_truetype reads the rest when the font cache opens it.
// * An install from before (version 1): content/fontcachesbm/<name>.json, the size of a cell, the DDS that holds the
//   glyphs' pixels (from the content folder) and "glyphs", each {"dwOffset", "slice", "x", "y", "channel"} with the
//   channel "b", "g", "r" or "a", in rising dwOffset. A missing field is refused by name, a glyph out of order or with
//   another channel naming its index.

#include <format>
#include <iterator>
#include <span>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/fontcache/fontcache_files_types.h"

namespace detip::native::assets {

namespace {

constexpr uint32_t kTrueTypeVersion = 0x00010000;
constexpr size_t kHeaderBytes = 12;
constexpr size_t kTableRecordBytes = 16;
constexpr std::string_view kChannels[] = {"b", "g", "r", "a"};

uint32_t BigU32(const uint8_t* p) {
  return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

bool Word(const nlohmann::json& object, const char* field, uint32_t* value) {
  if (!object.is_object() || !object.contains(field) || !object[field].is_number_unsigned()) return false;
  const uint64_t number = object[field].get<uint64_t>();
  *value = static_cast<uint32_t>(number);
  return number <= 0xFFFFFFFFull;
}

// The strike as a version 1 install keeps it.
bool LoadStrike(const ContentBytes& content, fontcache::fontcacheSbmFile_s& file, const auto& refuse) {
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("glyphs") || !json["glyphs"].is_array()) return refuse("is neither a TrueType font nor a strike's glyph list");
  if (!Word(json, "cellWidth", &file.cellWidth)) return refuse("lacks the field \"cellWidth\"");
  if (!Word(json, "cellHeight", &file.cellHeight)) return refuse("lacks the field \"cellHeight\"");
  if (!json.contains("texture") || !json["texture"].is_string()) return refuse("lacks the field \"texture\"");
  file.texture = json["texture"].get<std::string>();
  for (const nlohmann::json& entry : json["glyphs"]) {
    const size_t index = file.glyphs.size();
    fontcache::fontcacheSbmGlyph_s& glyph = file.glyphs.emplace_back();
    if (!Word(entry, "dwOffset", &glyph.dwOffset) || !Word(entry, "slice", &glyph.slice) || !Word(entry, "x", &glyph.x) || !Word(entry, "y", &glyph.y)) return refuse(std::format("glyph {} lacks one of dwOffset, slice, x, y", index));
    if (index > 0 && file.glyphs[index - 1].dwOffset >= glyph.dwOffset) return refuse(std::format("glyph {} is not after the one before it", index));
    const std::string channel = entry.contains("channel") && entry["channel"].is_string() ? entry["channel"].get<std::string>() : std::string();
    glyph.channel = static_cast<uint32_t>(std::size(kChannels));
    for (uint32_t c = 0; c < std::size(kChannels); ++c) {
      if (kChannels[c] == channel) glyph.channel = c;
    }
    if (glyph.channel == std::size(kChannels)) return refuse(std::format("glyph {} lacks a \"channel\" of b, g, r or a", index));
  }
  return true;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const std::span<const uint8_t> bytes = content.Bytes();
  const auto refuse = [&](std::string why) {
    *problem = request.file.string() + ": " + why;
    return false;
  };
  fontcache::fontcacheSbmFile_s file;
  if (bytes.size() >= kHeaderBytes && BigU32(bytes.data()) == kTrueTypeVersion) {
    const size_t tables = size_t(bytes[4]) << 8 | bytes[5];
    if (tables == 0 || kHeaderBytes + tables * kTableRecordBytes > bytes.size()) return refuse(std::format("its table directory of {} tables does not fit its {} bytes", tables, bytes.size()));
    file.font.assign(bytes.begin(), bytes.end());
  } else if (!LoadStrike(content, file, refuse)) {
    return false;
  }
  const uint32_t size = static_cast<uint32_t>(sizeof(file)) + records::BytesOf(file.font) + records::BytesOf(file.glyphs);
  return records::Give(std::move(file), size, out, problem);
}

}  // namespace

extern const Loader kLoaderFontcachesbm;
const Loader kLoaderFontcachesbm{
    .type = "fontcachesbm",
    .load = Load,
};

}  // namespace detip::native::assets
