// The font converter (docs/native_install.md 2.8): the 2 bitmap fonts of the localisation tools,
// aid_font_pinata_localisation_editors_arial_10bold and _12bold, each to a json file, content/font/<name>.json, and its
// glyph texture to a DDS beside it, content/font/<texture name>.dds. They are not in the pack: each is a caff of its
// own in Beta/font/, named by its aid (the same bytes are there a second time under a short hash, which the game's
// index names no asset for). No code of the retail game reads them (the debug database leaves the type out), so they
// are installed for the record and for tools.
//
// Each caff holds two assets: the font, the beta PDB's dbFont_s, and its texture (aid_texture_<the font's rest>), a
// dbTexture with its .gpu data. dbFont_s is a dbFontHeader_s (minUnicodeVal, maxUnicodeVal, numberOfFrames,
// textureHeight, glyphHeights, totalGlyphs, totalGlyphsRange, bitsPerInitalLookUpTableEntry, bitsForInitalLookUpTable,
// bytesForInitalLookUpTable), then three pointers: initialLookupTable (a bit packed table, an entry of
// bitsPerInitalLookUpTableEntry bits a character from minUnicodeVal, the low bits first, giving the character's glyph,
// 0 for none), lookupTable (a dbFontLookup_s a glyph: minU, minV, maxU, maxV) and texture (null in the file; the font's
// texture asset). The json keeps the header by the PDB's names, the characters that have a glyph and the glyphs:
//
//   {"asset": "aid_font_pinata_localisation_editors_arial_10bold", "aid": "2bddd1765d6424ff",
//    "header": {"minUnicodeVal": 33, ...}, "texture": "aid_texture_pinata_localisation_editors_arial_10bold",
//    "initialLookupTable": [{"char": 33, "glyph": 1}, ...],
//    "lookupTable": [{"minU": 0.00390625, "minV": 0.00390625, "maxU": 0.03125, "maxV": 0.06640625}, ...]}
//
// The texture is converted as the texture converter converts every texture (textures.h), to font/<its name>.dds. The
// converter refuses a caff of any other shape: not two assets, a lookup table outside the asset or of another size
// than totalGlyphsRange entries of the header's bits, a glyph past totalGlyphs, a texture pointer that is set.

#include <bit>
#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/textures.h"

namespace detip::install {

extern const Converter kFontConverter;

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"font"};
constexpr std::string_view kFolder = "font/";
constexpr std::string_view kSourceFolder = "Beta/font/";

// dbFont_s: the header's ten words, then initialLookupTable, lookupTable and texture.
constexpr const char* kHeaderNames[] = {"minUnicodeVal", "maxUnicodeVal", "numberOfFrames", "textureHeight", "glyphHeights", "totalGlyphs", "totalGlyphsRange", "bitsPerInitalLookUpTableEntry", "bitsForInitalLookUpTable", "bytesForInitalLookUpTable"};
constexpr bool kHeaderFloat[] = {false, false, false, true, true, false, false, false, false, false};
constexpr uint32_t kInitialLookupTableAt = 40, kLookupTableAt = 44, kTextureAt = 48, kFontBytes = 52;
constexpr uint32_t kLookupBytes = 16;  // dbFontLookup_s
constexpr const char* kLookupNames[] = {"minU", "minV", "maxU", "maxV"};

// The shortest text that reads back to the same float.
std::string FloatText(float value) {
  std::string out = std::format("{}", value);
  if (out.find_first_of(".en") == std::string::npos) out += ".0";
  return out;
}

struct Converted {
  std::string json;
  std::string texture;  // the texture asset's name
  std::vector<uint8_t> dds;
  uint32_t characters = 0;
  uint32_t glyphs = 0;
};

// The font's json and its texture's DDS from its caff; none, with *why, when the caff is not the shape it should be.
std::optional<Converted> ConvertFont(const Caff& caff, const std::string& name, const std::string& aid, std::string* why) {
  if (caff.assets.size() != 2) {
    *why = std::format("a font caff holds {} assets, not two", caff.assets.size());
    return std::nullopt;
  }
  const AssetReader font(caff, 0);
  if (!font.Has(0, kFontBytes)) {
    *why = "the font is shorter than its dbFont_s";
    return std::nullopt;
  }
  Converted out;
  std::string header;
  for (uint32_t i = 0; i < std::size(kHeaderNames); ++i) {
    header += std::format("{}\"{}\": {}", i == 0 ? "" : ", ", kHeaderNames[i], kHeaderFloat[i] ? FloatText(font.F32(4 * i)) : std::to_string(font.I32(4 * i)));
  }
  const int32_t minChar = font.I32(0);
  const uint32_t glyphs = font.U32(20);
  const uint32_t range = font.U32(24);
  const uint32_t bits = font.U32(28);
  const uint32_t bytes = font.U32(36);
  const std::optional<uint32_t> table = font.DataPointer(kInitialLookupTableAt);
  const std::optional<uint32_t> lookups = font.DataPointer(kLookupTableAt);
  if (!table || !lookups) {
    *why = std::format("its initialLookupTable ({}) or lookupTable ({}) does not point into the font", table.has_value(), lookups.has_value());
    return std::nullopt;
  }
  if (bits == 0 || bits > 32 || uint64_t(range) * bits > uint64_t(bytes) * 8 || !font.Has(*table, bytes) || !font.Has(*lookups, uint64_t(glyphs) * kLookupBytes)) {
    *why = "its lookup tables are not the size its header says";
    return std::nullopt;
  }
  // The texture pointer is null in the file, or points at the font's texture asset.
  if (const std::optional<AssetReader::Target> texture = font.Pointer(kTextureAt); texture && texture->section != caff.assets[1].data_section) {
    *why = std::format("its texture points into section {}, not its texture's", texture->section);
    return std::nullopt;
  }
  // The initial lookup table: an entry of `bits` bits a character, the low bits of each byte first.
  std::string characters;
  for (uint32_t i = 0; i < range; ++i) {
    uint64_t glyph = 0;
    for (uint32_t b = 0; b < bits; ++b) {
      const uint64_t bit = uint64_t(i) * bits + b;
      glyph |= uint64_t((font.U8(*table + uint32_t(bit / 8)) >> (bit % 8)) & 1) << b;
    }
    if (glyph == 0) continue;
    if (glyph >= glyphs) {
      *why = std::format("character {} names glyph {} of {}", minChar + int64_t(i), glyph, glyphs);
      return std::nullopt;
    }
    characters += std::format("{}\n  {{\"char\": {}, \"glyph\": {}}}", out.characters == 0 ? "" : ",", minChar + int64_t(i), glyph);
    ++out.characters;
  }
  std::string lookupText;
  for (uint32_t g = 0; g < glyphs; ++g) {
    std::string entry;
    for (uint32_t f = 0; f < 4; ++f) entry += std::format("{}\"{}\": {}", f == 0 ? "" : ", ", kLookupNames[f], FloatText(font.F32(*lookups + g * kLookupBytes + 4 * f)));
    lookupText += std::format("{}\n  {{{}}}", g == 0 ? "" : ",", entry);
  }
  out.glyphs = glyphs;

  // The texture, converted as every texture is.
  const TextureOwner owner{name, std::string(kTypes[0]), aid};
  for (ConvertedTexture& texture : ConvertCaffTextures(caff, owner)) {
    if (!texture.problem.empty()) {
      *why = "its texture: " + texture.problem;
      return std::nullopt;
    }
    out.dds = std::move(texture.dds);
  }
  out.texture = caff.contents.tags[1].name;
  if (out.dds.empty() || !out.texture.starts_with("aid_texture_")) {
    *why = "its second asset is not a texture";
    return std::nullopt;
  }
  out.json = std::format("{{\n \"asset\": {},\n \"aid\": {},\n \"header\": {{{}}},\n \"texture\": {},\n \"initialLookupTable\": [{}\n ],\n \"lookupTable\": [{}\n ]\n}}\n", nlohmann::json(name).dump(), nlohmann::json(aid).dump(), header, nlohmann::json(out.texture).dump(), characters, lookupText);
  return out;
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kFontConverter);
    return result;
  }
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("fonts: could not open the journal");
    return result;
  }
  uint32_t converted = 0, current = 0;
  for (const GameName& name : work.index.names()) {
    if (name.type != kTypes[0]) continue;
    const std::optional<uint64_t> aid = work.index.AidOf(name);
    if (!aid) {
      result.problems.push_back(name.name + ": no aid");
      continue;
    }
    const std::string input = std::string(kSourceFolder) + AidText(*aid);
    const std::optional<std::vector<uint8_t>> bytes = work.source.ReadAll(input);
    if (!bytes) {
      result.problems.push_back(input + ": not in the source");
      continue;
    }
    OutputRecord json;
    json.path = std::string(kFolder) + name.name + ".json";
    json.asset = name.name;
    json.input_file = input;
    json.input_size = bytes->size();
    json.input_hash = HashText(bytes->data(), bytes->size());
    // The texture's output is named once the caff is read; a current json says the texture beside it is current too.
    if (WholeOutputCurrent(work, kFontConverter, json)) {
      for (const auto& [path, record] : work.previous) {
        if (record.converter == kFontConverter.name && record.input_file == input) result.outputs[path] = record;
      }
      ++current;
      continue;
    }
    std::string why;
    const std::optional<Caff> caff = ReadCaff(*bytes, &why);
    const std::optional<Converted> font = caff ? ConvertFont(*caff, name.name, AidText(*aid), &why) : std::nullopt;
    if (!font) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    OutputRecord dds = json;
    dds.path = std::string(kFolder) + font->texture + ".dds";
    dds.asset = font->texture;
    json.facts = {{"asset", name.name}, {"aid", AidText(*aid)}, {"characters", font->characters}, {"glyphs", font->glyphs}, {"texture", font->texture}};
    dds.facts = {{"asset", font->texture}, {"font", name.name}};
    if (!WriteWholeOutput(work, kFontConverter, json, std::span(reinterpret_cast<const uint8_t*>(font->json.data()), font->json.size()), journal, &why) || !WriteWholeOutput(work, kFontConverter, dds, font->dds, journal, &why)) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    result.outputs[json.path] = json;
    result.outputs[dds.path] = dds;
    ++converted;
  }
  journal.Close();
  result.summary.push_back(std::format("Fonts: {} outputs installed, {} fonts converted now, {} current from before, in {:.1f} s", result.outputs.size(), converted, current, std::chrono::duration<double>(Clock::now() - start).count()));
  return result;
}

}  // namespace

const Converter kFontConverter{
    .name = "font",
    .option = "fonts",
    .version = kVersion,
    .types = kTypes,
    .run = Run,
};

}  // namespace detip::install
