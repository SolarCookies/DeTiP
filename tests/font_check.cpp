// font_check: the installed bitmap fonts, as the font loader gives them (the native record db::dbFont_s,
// game/db/db_types.h), against the game's own caffs (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/font.cpp, the loader assets/loaders/font.cpp).
//
// No stage 1 code reads a font (the debug database leaves the type out), so this reads each caff as the beta PDB lays
// dbFont_s out: for every font asset of the install's index.csv it reads Beta/font/<its aid> with the installer's caff
// reader, takes the header's ten members, unpacks the initial lookup table (an entry of bitsPerInitalLookUpTableEntry
// bits a character, the low bits first) and reads the lookup table, loads content/font/<name>.json through the loader
// and compares: every header member, every character's glyph, every glyph's four texture coordinates (their bits), the
// texture's name (the caff's second asset) and that its DDS is installed.
//
// Usage: font_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no font assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/db/db_types.h"
#include "install/dds.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderFont;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace db = detip::native::db;

constexpr int kSkipped = 77;

bool SameFloat(float a, float b) { return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b); }

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: font_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  native::assets::Index index;
  std::string why;
  if (!fs::exists(game / "Beta" / "font") || !index.Load(content, &why) || index.CountOfType("font") == 0) {
    std::printf("font_check: skipped (no game under %s or no font assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t fonts = 0, same = 0, characters = 0, glyphs = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "font") continue;
    ++fonts;
    const std::optional<std::vector<uint8_t>> bytes = tests::ReadFile(game / "Beta" / "font" / native::assets::AidText(row.aid));
    const std::optional<install::Caff> caff = bytes ? install::ReadCaff(*bytes, &why) : std::nullopt;
    if (!caff || caff->assets.size() != 2 || row.file.empty()) {
      failures.Fail("%s: its caff was not read from the game, or it is not installed", row.name.c_str());
      continue;
    }
    const install::AssetReader font(*caff, 0);
    native::assets::Loaded loaded;
    std::string problem;
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    if (!native::assets::kLoaderFont.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const db::dbFont_s*>(loaded.data);
    const int before = failures.Count();
    const db::dbFontHeader_s& h = record.header;
    const int32_t words[] = {h.minUnicodeVal, h.maxUnicodeVal, h.numberOfFrames, 0, 0, h.totalGlyphs, h.totalGlyphsRange, h.bitsPerInitalLookUpTableEntry, h.bitsForInitalLookUpTable, h.bytesForInitalLookUpTable};
    for (uint32_t w = 0; w < 10; ++w) {
      if (w == 3 || w == 4) continue;
      if (words[w] != font.I32(4 * w)) failures.Fail("%s: header word %u is %d, the caff's %d", row.name.c_str(), w, words[w], font.I32(4 * w));
    }
    if (!SameFloat(h.textureHeight, font.F32(12)) || !SameFloat(h.glyphHeights, font.F32(16))) failures.Fail("%s: textureHeight or glyphHeights differ from the caff's", row.name.c_str());
    const std::optional<uint32_t> table = font.DataPointer(40);
    const std::optional<uint32_t> lookups = font.DataPointer(44);
    const uint32_t bits = font.U32(28);
    if (!table || !lookups || record.initialLookupTable.size() != font.U32(24) || record.lookupTable.size() != font.U32(20)) {
      failures.Fail("%s: its tables are not the caff's size", row.name.c_str());
    } else {
      for (uint32_t c = 0; c < record.initialLookupTable.size(); ++c) {
        uint32_t glyph = 0;
        for (uint32_t b = 0; b < bits; ++b) {
          const uint64_t bit = uint64_t(c) * bits + b;
          glyph |= uint32_t((font.U8(*table + uint32_t(bit / 8)) >> (bit % 8)) & 1) << b;
        }
        ++characters;
        if (record.initialLookupTable[c] != glyph) failures.Fail("%s: character %d has glyph %u, the caff %u", row.name.c_str(), h.minUnicodeVal + int32_t(c), record.initialLookupTable[c], glyph);
      }
      for (uint32_t g = 0; g < record.lookupTable.size(); ++g) {
        const db::dbFontLookup_s& lookup = record.lookupTable[g];
        const float values[] = {lookup.minU, lookup.minV, lookup.maxU, lookup.maxV};
        ++glyphs;
        for (uint32_t f = 0; f < 4; ++f) {
          if (!SameFloat(values[f], font.F32(*lookups + 16 * g + 4 * f))) failures.Fail("%s: glyph %u's coordinate %u differs from the caff's", row.name.c_str(), g, f);
        }
      }
    }
    if (record.texture != caff->contents.tags[1].name) failures.Fail("%s: its texture is %s, the caff's %s", row.name.c_str(), record.texture.c_str(), caff->contents.tags[1].name.c_str());
    const std::optional<std::vector<uint8_t>> dds = tests::ReadFile(content / "font" / (record.texture + ".dds"));
    if (!dds || !install::ReadDdsHeader(*dds)) failures.Fail("%s: its texture font/%s.dds is not installed", row.name.c_str(), record.texture.c_str());
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("font: %u fonts, %u the same as their caff, %u characters and %u glyphs compared\n", fonts, same, characters, glyphs);
  if (failures.Count() > 0) {
    std::printf("font_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("font_check: all match\n");
  return 0;
}
