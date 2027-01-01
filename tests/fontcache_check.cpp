// fontcache_check: the installed font cache files, as the fontcacheabc and fontcachesbm loaders give them (the native
// records fontcache::fontcacheAbcFile_s and fontcacheSbmFile_s, game/fontcache/fontcache_files_types.h), against the
// game's own files (docs/native_install.md 10, Adding an asset type; the converters are
// install/converters/fontcacheabc.cpp and fontcachesbm.cpp, the loaders assets/loaders/ of the same
// names).
//
// The game finds its font files through its language's meta font list, Beta/vincedata/metafont_<language>.ini (the
// euroabc and eurobitmap lines), and reads them as MetaFontCollection and CResourceLoader did (docs/re/ui_style.md
// 2.1). So for every fontcacheabc asset of the install's index.csv this reads the file its list names, inflates its
// 65535 ABCInfo records, loads content/fontcacheabc/<name>.json through the loader and compares the head and every
// record field by field. For every fontcachesbm asset it walks the file's glyph streams as CResourceLoader inflates
// them, loads content/fontcachesbm/<name>.ttf (the font the installer traced from them) through the loader, opens it
// with stb_truetype, and checks that every character the same language's ABC file gives a glyph maps to one whose
// advance is its A + B + C, and that the glyph drawn at the strike's size covers what its cell covers: the ink's total
// within kAreaTolerance of the cell's, and the coverage pixel by pixel within kPixelTolerance of it on the whole. The
// worst glyph of each font is printed.
//
// Usage: fontcache_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no font cache assets.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <miniz.h>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/fontcache/fontcache_files_types.h"
#include "install/dds.h"
#include "tests/pack_reader.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imstb_truetype.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace detip::native::assets {
extern const Loader kLoaderFontcacheabc;
extern const Loader kLoaderFontcachesbm;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace fontcache = detip::native::fontcache;

constexpr int kSkipped = 77;
constexpr uint32_t kHeadBytes = 5;
constexpr uint32_t kRecordBytes = 8;
constexpr uint32_t kCell = 48;
constexpr uint32_t kCellBytes = kCell * kCell / 2;
constexpr float kAreaTolerance = 0.16f;   // a traced glyph's ink, against its cell's (a share of it, or a pixel; a
                                          // one pixel line traces a little wider than its coverage)
constexpr float kPixelTolerance = 0.35f;  // the coverage's difference summed over the cell, a share of the cell's ink

// The file a language's meta font list names on its `key` line, as a path under the game folder.
std::optional<fs::path> ListedFile(const fs::path& game, const std::string& asset, const std::string& key) {
  const size_t pinata = asset.find("_pinata_");
  if (pinata == std::string::npos) return std::nullopt;
  const std::optional<std::vector<uint8_t>> list = tests::ReadFile(game / "Beta" / "vincedata" / ("metafont_" + asset.substr(pinata + 8) + ".ini"));
  if (!list) return std::nullopt;
  const std::string text(list->begin(), list->end());
  const std::string prefix = key + "=GAME:\\";
  const size_t at = text.find(prefix);
  if (at == std::string::npos) return std::nullopt;
  std::string path = text.substr(at + prefix.size(), text.find_first_of("{\r\n", at) - at - prefix.size());
  for (char& c : path) {
    if (c == '\\') c = '/';
  }
  return game / fs::path(path);
}

// Loads an asset's installed file through a loader; null (failed) when it refuses it.
const void* LoadRecord(const native::assets::Loader& loader, const native::assets::IndexRow& row, const fs::path& content, const native::assets::Index& index, native::assets::Loaded& loaded, tests::Failures& failures) {
  if (row.file.empty()) {
    failures.Fail("%s: not installed", row.name.c_str());
    return nullptr;
  }
  std::string problem;
  const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
  if (!loader.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
    failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
    return nullptr;
  }
  return loaded.data;
}

std::string Language(const std::string& asset) { return asset.substr(asset.find("_pinata_") + 8); }

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: fontcache_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  native::assets::Index index;
  std::string why;
  if (!fs::exists(game / "Beta" / "vincedata") || !index.Load(content, &why) || (index.CountOfType("fontcacheabc") == 0 && index.CountOfType("fontcachesbm") == 0)) {
    std::printf("fontcache_check: skipped (no game under %s or no font cache assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  // Each language's ABC records, for the fonts.
  std::map<std::string, fontcache::fontcacheAbcFile_s> abcs;
  uint32_t abcFiles = 0, records = 0, sbmFiles = 0, glyphs = 0;
  uint64_t pixels = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type == "fontcacheabc") {
      ++abcFiles;
      const std::optional<fs::path> path = ListedFile(game, row.name, "euroabc");
      const std::optional<std::vector<uint8_t>> file = path ? tests::ReadFile(*path) : std::nullopt;
      std::vector<uint8_t> inflated(size_t(fontcache::fontcacheAbcFile_s::kCharacters) * kRecordBytes);
      mz_ulong length = mz_ulong(inflated.size());
      if (!file || file->size() <= kHeadBytes || mz_uncompress(inflated.data(), &length, file->data() + kHeadBytes, mz_ulong(file->size() - kHeadBytes)) != MZ_OK || length != inflated.size()) {
        failures.Fail("%s: its file was not read from the game", row.name.c_str());
        continue;
      }
      native::assets::Loaded loaded;
      const auto* record = static_cast<const fontcache::fontcacheAbcFile_s*>(LoadRecord(native::assets::kLoaderFontcacheabc, row, content, index, loaded, failures));
      if (record == nullptr) continue;
      const uint8_t head[] = {record->version, record->unknown01, record->cFontHeight, record->ucBitPerPixel, record->ucXuiPointHeight};
      if (std::memcmp(head, file->data(), kHeadBytes) != 0) failures.Fail("%s: its head differs from the file's", row.name.c_str());
      if (record->characters.size() != fontcache::fontcacheAbcFile_s::kCharacters) failures.Fail("%s: %zu characters", row.name.c_str(), record->characters.size());
      for (uint32_t c = 0; c < fontcache::fontcacheAbcFile_s::kCharacters && c < record->characters.size(); ++c) {
        const uint8_t* expected = inflated.data() + size_t(c) * kRecordBytes;
        const fontcache::ABCInfo& info = record->characters[c];
        ++records;
        if (info.dwOffset != install::LoadBigU32(expected) || info.cIndex != expected[4] || info.cA != int8_t(expected[5]) || info.cB != int8_t(expected[6]) || info.cC != int8_t(expected[7])) {
          failures.Fail("%s: character %u differs from the file's record", row.name.c_str(), c + 1);
        }
      }
      abcs[Language(row.name)] = *record;
      loaded.release(loaded.data);
    }
  }
  // The fonts, against their strikes and their language's ABC records.
  uint32_t outlined = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "fontcachesbm") continue;
    ++sbmFiles;
    const std::optional<fs::path> path = ListedFile(game, row.name, "eurobitmap");
    const std::optional<std::vector<uint8_t>> file = path ? tests::ReadFile(*path) : std::nullopt;
    const auto abc = abcs.find(Language(row.name));
    if (!file || abc == abcs.end()) {
      failures.Fail("%s: its file or its language's ABC records were not read", row.name.c_str());
      continue;
    }
    native::assets::Loaded loaded;
    const auto* record = static_cast<const fontcache::fontcacheSbmFile_s*>(LoadRecord(native::assets::kLoaderFontcachesbm, row, content, index, loaded, failures));
    if (record == nullptr) continue;
    stbtt_fontinfo font{};
    int ascent = 0, descent = 0, gap = 0;
    if (stbtt_InitFont(&font, record->font.data(), stbtt_GetFontOffsetForIndex(record->font.data(), 0)) == 0) {
      failures.Fail("%s: stb_truetype does not read its font", row.name.c_str());
      loaded.release(loaded.data);
      continue;
    }
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
    const float unitsPerPixel = float(ascent - descent + gap) / float(abc->second.cFontHeight);
    const float baseline = float(ascent) / unitsPerPixel;
    // Every stream of the file, as CResourceLoader inflates a glyph, by its offset.
    std::map<uint32_t, std::vector<uint8_t>> cells;
    for (size_t at = 0; at < file->size();) {
      mz_stream stream{};
      mz_inflateInit(&stream);
      uint8_t cell[kCellBytes + 1];
      stream.next_in = file->data() + at;
      stream.avail_in = mz_uint32(file->size() - at);
      stream.next_out = cell;
      stream.avail_out = sizeof(cell);
      const int status = mz_inflate(&stream, MZ_FINISH);
      const size_t usedBytes = file->size() - at - stream.avail_in;
      const bool whole = status == MZ_STREAM_END && sizeof(cell) - stream.avail_out == kCellBytes;
      mz_inflateEnd(&stream);
      if (!whole || usedBytes == 0) {
        failures.Fail("%s: the stream at +0x%zx is not a glyph", row.name.c_str(), at);
        break;
      }
      std::vector<uint8_t>& pixels = cells[uint32_t(at)];
      pixels.resize(size_t(kCell) * kCell);
      for (uint32_t p = 0; p < kCell * kCell; ++p) pixels[p] = (cell[p / 2] >> (p % 2 == 0 ? 0 : 4)) & 0xF;
      at += usedBytes;
    }
    // The strike's first stream (the box at offset 0, no character's) is the font's .notdef.
    if (int(cells.size()) != font.numGlyphs) failures.Fail("%s: the strike has %zu glyphs, the font %d", row.name.c_str(), cells.size(), font.numGlyphs);
    // Each character with a glyph, drawn at the strike's size onto its cell's grid.
    float worstShare = 0.0f;
    uint32_t worstCharacter = 0;
    std::vector<uint8_t> drawn(size_t(kCell) * kCell);
    for (uint32_t c = 0; c < abc->second.characters.size(); ++c) {
      const fontcache::ABCInfo& info = abc->second.characters[c];
      const auto cell = info.dwOffset != 0 ? cells.find(info.dwOffset) : cells.end();
      if (cell == cells.end()) continue;
      ++glyphs;
      const int glyph = stbtt_FindGlyphIndex(&font, int(c + 1));
      int advance = 0, lsb = 0;
      stbtt_GetGlyphHMetrics(&font, glyph, &advance, &lsb);
      if (glyph == 0 || float(advance) != float(info.cA + info.cB + info.cC) * unitsPerPixel) {
        failures.Fail("%s: character %u has no glyph or its advance %d is not its widths'", row.name.c_str(), c + 1, advance);
        continue;
      }
      const float scale = 1.0f / unitsPerPixel;
      int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
      stbtt_GetGlyphBitmapBox(&font, glyph, scale, scale, &x0, &y0, &x1, &y1);
      std::fill(drawn.begin(), drawn.end(), uint8_t(0));
      // The glyph's origin is the cell's column -A on the baseline's row.
      const int left = x0 - info.cA, top = y0 + int(baseline);
      if (x1 > x0 && y1 > y0 && left >= 0 && top >= 0 && left + (x1 - x0) <= int(kCell) && top + (y1 - y0) <= int(kCell)) {
        stbtt_MakeGlyphBitmap(&font, drawn.data() + size_t(top) * kCell + size_t(left), x1 - x0, y1 - y0, int(kCell), scale, scale, glyph);
        ++outlined;
      } else if (x1 > x0 && y1 > y0) {
        failures.Fail("%s: character %u's glyph reaches outside its cell", row.name.c_str(), c + 1);
        continue;
      }
      float ink = 0.0f, traced = 0.0f, difference = 0.0f;
      for (uint32_t p = 0; p < kCell * kCell; ++p) {
        const float want = float(cell->second[p]) / 15.0f, got = float(drawn[p]) / 255.0f;
        ink += want;
        traced += got;
        difference += std::fabs(want - got);
        ++pixels;
      }
      if (std::fabs(traced - ink) > std::max(1.0f, kAreaTolerance * ink)) failures.Fail("%s: character %u's glyph covers %.1f pixels, its cell %.1f", row.name.c_str(), c + 1, traced, ink);
      const float share = ink > 0.0f ? difference / ink : 0.0f;
      if (ink > 4.0f && share > worstShare) {
        worstShare = share;
        worstCharacter = c + 1;
      }
      if (ink > 4.0f && share > kPixelTolerance) failures.Fail("%s: character %u's glyph differs from its cell by %.0f%% of its ink", row.name.c_str(), c + 1, share * 100.0f);
    }
    std::printf("%s: %zu strike glyphs; the worst traced glyph, U+%04X, differs from its cell by %.0f%% of its ink\n", row.name.c_str(), cells.size(), worstCharacter, worstShare * 100.0f);
    loaded.release(loaded.data);
  }
  uint32_t linked = outlined;

  std::printf("fontcache: %u ABC files (%u records), %u fonts (%u characters, %u of them inked, %llu pixels compared)\n", abcFiles, records, sbmFiles, glyphs, linked, static_cast<unsigned long long>(pixels));
  if (failures.Count() > 0) {
    std::printf("fontcache_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("fontcache_check: all match\n");
  return 0;
}
