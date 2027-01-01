// The fontcachesbm converter (docs/native_install.md 2.8, docs/native_fonts.md): the font cache's 4 strike bitmap files,
// aid_fontcachesbm_pinata_<english, japanese, korean, tradchinese>, each traced into a TrueType font,
// content/fontcachesbm/<name>.ttf. They are not in the pack: each is a file of Beta/fontcachesbm/ that its language's
// meta font list names (fontcache_files.h), beside the ABC metrics file the list names with it. On the console the font
// cache inflated a glyph from the strike on demand (CResourceLoader::DoResourceProcess, 82AD1608) into one 4 bit channel
// of a cell of its 1920 x 1920 A4R4G4B4 glyph cache (docs/re/ui.md 7.2); natively the game samples the font file.
//
// The strike (docs/re/ui_style.md 2.1) is one zlib stream after another from its first byte, each a glyph: a 48 x 48
// cell at 4 bits a pixel, two pixels a byte with the left one in the low nibble, row 0 the top of the line. A glyph is
// found by its stream's offset, the dwOffset of the characters' ABCInfo records (fontcacheabc). The cell's column 0 is the glyph's A width right of the pen, and its ink fills the B width
// with an empty column each side.
//
// The font, of the 33,973 characters the strike has a glyph for:
//
// * one glyph for each character with a glyph stream, in character order, its outline traced from its cell
//   (install/font/font_trace.h) and its advance the character's A + B + C. The advances and the line are exact: a
//   strike pixel is kUnitsPerPixel font units. The characters without one (dwOffset 0) share .notdef, traced from the
//   stream at offset 0 (a box), which the console's cache drew for them.
// * the baseline under the H's ink, the ascender that far up from it and the descender the rest of the ABC head's
//   cFontHeight down, so ascender minus descender is the game's line (47 pixels).
// * the em the strike was rasterised at, from the meta font list's first line ("; pinata english at 45").
//
// The game keeps reading the ABC file for its metrics (as the console did), so the widths XUI lays text out with do not
// depend on the outlines. The font is what any font tool opens, and what a modder may replace.
//
// Version 1 wrote the strike as a json list and a DDS of the console's cache pages; this version removes the pages.
// The converter refuses a strike whose streams do not each inflate to one 1152 byte cell or do not end with the file.

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <miniz.h>

#include "install/converters/converter.h"
#include "install/converters/fontcache_files.h"
#include "install/font/font_trace.h"
#include "install/font/truetype.h"
#include "install/work_queue.h"

namespace detip::install {

extern const Converter kFontCacheSbmConverter;

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kVersion = 2;
constexpr std::string_view kTypes[] = {"fontcachesbm"};
constexpr std::string_view kFolder = "fontcachesbm/";
constexpr uint32_t kCell = 48;                          // a glyph's cell, square
constexpr uint32_t kCellBytes = kCell * kCell / 2;      // 4 bits a pixel
constexpr uint32_t kCoverageMax = 15;
constexpr uint32_t kAbcHeadBytes = 5;
constexpr uint32_t kAbcRecords = 65535;
constexpr uint32_t kAbcRecordBytes = 8;
constexpr int32_t kUnitsPerPixel = 32;                  // font units a strike pixel
constexpr int32_t kDefaultEm = 45;                      // the size the strike was made at, when the list does not say
constexpr int32_t kDefaultBaseline = 34;                // rows from the top of the line, when the strike has no H
constexpr uint32_t kGlyphsPerJob = 64;

// One glyph's stream inflated from `at`: its cell and the bytes the stream took; none when it is not one.
std::optional<std::vector<uint8_t>> InflateGlyph(const std::vector<uint8_t>& file, size_t at, size_t* used) {
  mz_stream stream{};
  if (mz_inflateInit(&stream) != MZ_OK) return std::nullopt;
  std::vector<uint8_t> cell(kCellBytes + 1);
  stream.next_in = file.data() + at;
  stream.avail_in = mz_uint32(file.size() - at);
  stream.next_out = cell.data();
  stream.avail_out = mz_uint32(cell.size());
  const int status = mz_inflate(&stream, MZ_FINISH);
  const size_t out = cell.size() - stream.avail_out;
  *used = file.size() - at - stream.avail_in;
  mz_inflateEnd(&stream);
  if (status != MZ_STREAM_END || out != kCellBytes) return std::nullopt;
  cell.resize(kCellBytes);
  return cell;
}

// A cell's coverage, a byte a pixel (0 to 15), row after row.
std::vector<uint8_t> Unpack(const std::vector<uint8_t>& cell) {
  std::vector<uint8_t> pixels(size_t(kCell) * kCell);
  for (uint32_t p = 0; p < pixels.size(); ++p) pixels[p] = (cell[p / 2] >> (p % 2 == 0 ? 0 : 4)) & 0xF;
  return pixels;
}

struct AbcRecord {
  uint32_t dwOffset = 0;
  int8_t a = 0, b = 0, c = 0;
  bool present = false;
};

struct Abc {
  uint8_t fontHeight = 0;
  std::vector<AbcRecord> records;  // records[ch - 1]
};

std::optional<Abc> ReadAbc(const std::vector<uint8_t>& file, std::string* why) {
  if (file.size() <= kAbcHeadBytes || file[0] != 1) {
    *why = "the ABC file is not one of version 1";
    return std::nullopt;
  }
  std::vector<uint8_t> raw(size_t(kAbcRecords) * kAbcRecordBytes);
  mz_ulong length = mz_ulong(raw.size());
  if (mz_uncompress(raw.data(), &length, file.data() + kAbcHeadBytes, mz_ulong(file.size() - kAbcHeadBytes)) != MZ_OK || length != raw.size()) {
    *why = std::format("the ABC file's stream does not inflate to {} records", kAbcRecords);
    return std::nullopt;
  }
  Abc abc;
  abc.fontHeight = file[2];
  abc.records.resize(kAbcRecords);
  for (uint32_t i = 0; i < kAbcRecords; ++i) {
    const uint8_t* r = raw.data() + size_t(i) * kAbcRecordBytes;
    bool empty = true;
    for (uint32_t k = 0; k < kAbcRecordBytes; ++k) empty = empty && r[k] == 0;
    AbcRecord& out = abc.records[i];
    out.present = !empty;
    out.dwOffset = uint32_t(r[0]) << 24 | uint32_t(r[1]) << 16 | uint32_t(r[2]) << 8 | r[3];
    out.a = int8_t(r[5]);
    out.b = int8_t(r[6]);
    out.c = int8_t(r[7]);
  }
  return abc;
}

// The size the meta font list says its strike was made at ("; pinata english at 45").
int32_t EmOf(Source& source, std::string_view asset) {
  const size_t pinata = asset.find("_pinata_");
  if (pinata == std::string_view::npos) return kDefaultEm;
  const std::optional<std::vector<uint8_t>> bytes = source.ReadAll("Beta/vincedata/metafont_" + std::string(asset.substr(pinata + 8)) + ".ini");
  if (!bytes) return kDefaultEm;
  const std::string text(bytes->begin(), bytes->end());
  const size_t at = text.find(" at ");
  const size_t line = text.find_first_of("\r\n");
  if (at == std::string::npos || (line != std::string::npos && at > line)) return kDefaultEm;
  const int32_t em = std::atoi(text.c_str() + at + 4);
  return em > 0 && em < 256 ? em : kDefaultEm;
}

// The family name of a strike's font: "Pinata", then its language for any but English ("Pinata Traditional Chinese").
std::string FamilyOf(std::string_view asset) {
  const size_t pinata = asset.find("_pinata_");
  const std::string language = pinata == std::string_view::npos ? std::string() : std::string(asset.substr(pinata + 8));
  static const std::map<std::string, std::string, std::less<>> kNames = {{"english", ""}, {"japanese", " Japanese"}, {"korean", " Korean"}, {"tradchinese", " Traditional Chinese"}, {"simpchinese", " Simplified Chinese"}};
  const auto found = kNames.find(language);
  return "Pinata" + (found != kNames.end() ? found->second : " " + language);
}

// The outlines traced so far, for every font of the run: the languages' strikes share most of their glyphs. Any thread.
class SharedOutlines {
 public:
  font::Outline Trace(const std::vector<uint8_t>& cell, const font::GridPlacement& placement) {
    const std::string key = std::format("{} {} {}", HashText(cell.data(), cell.size()), placement.left, placement.top);
    {
      std::lock_guard lock(mutex_);
      if (const auto found = traced_.find(key); found != traced_.end()) return found->second;
    }
    font::Outline outline = font::TraceGlyph(cell.data(), kCell, kCell, kCoverageMax, placement);
    std::lock_guard lock(mutex_);
    return traced_.emplace(key, std::move(outline)).first->second;
  }

 private:
  std::mutex mutex_;
  std::unordered_map<std::string, font::Outline> traced_;
};

struct Converted {
  std::vector<uint8_t> font;
  uint32_t glyphs = 0;
  uint32_t outlines = 0;
};

std::optional<Converted> ConvertSbm(const std::vector<uint8_t>& file, const Abc& abc, const std::string& asset, int32_t em, SharedOutlines& outlines, const WholeWork& work, double before, double share, std::string* why) {
  // Every stream, by its offset.
  std::map<uint32_t, std::vector<uint8_t>> cells;
  for (size_t at = 0; at < file.size();) {
    size_t used = 0;
    std::optional<std::vector<uint8_t>> cell = InflateGlyph(file, at, &used);
    if (!cell || used == 0) {
      *why = std::format("the stream at +0x{:X} is not one {} byte glyph", at, kCellBytes);
      return std::nullopt;
    }
    cells.emplace(uint32_t(at), Unpack(*cell));
    at += used;
  }
  const auto cellOf = [&](const AbcRecord& record) -> const std::vector<uint8_t>* {
    if (record.dwOffset == 0) return nullptr;
    const auto found = cells.find(record.dwOffset);
    return found != cells.end() ? &found->second : nullptr;
  };

  // The baseline: under the H's ink.
  int32_t baseline = kDefaultBaseline;
  if (const std::vector<uint8_t>* h = cellOf(abc.records['H' - 1])) {
    for (int32_t row = int32_t(kCell) - 1; row >= 0; --row) {
      bool ink = false;
      for (uint32_t x = 0; x < kCell; ++x) ink = ink || (*h)[size_t(row) * kCell + x] != 0;
      if (ink) {
        baseline = row + 1;
        break;
      }
    }
  }

  font::TrueTypeFont out;
  out.family = FamilyOf(asset);
  out.description = "Traced from the font cache strike of Viva Pinata: Trouble in Paradise by the DeTiP installer";
  out.unitsPerEm = uint16_t(em * kUnitsPerPixel);
  out.ascender = int16_t(baseline * kUnitsPerPixel);
  out.descender = int16_t((baseline - int32_t(abc.fontHeight)) * kUnitsPerPixel);
  out.lineGap = 0;
  // A character with a glyph gets one; the others (their dwOffset 0, every one with the same widths) are drawn with
  // the strike's first glyph, the box at offset 0, as the console's cache drew them: .notdef.
  std::vector<const std::vector<uint8_t>*> sources;
  const AbcRecord* missing = nullptr;
  for (uint32_t ch = 1; ch < kAbcRecords; ++ch) {
    const AbcRecord& record = abc.records[ch - 1];
    const std::vector<uint8_t>* cell = cellOf(record);
    if (cell == nullptr) {
      if (missing == nullptr && record.present && record.dwOffset == 0) missing = &record;
      continue;
    }
    font::TrueTypeGlyph& glyph = out.glyphs.emplace_back();
    glyph.character = uint16_t(ch);
    glyph.advance = uint16_t(std::max(0, (record.a + record.b + record.c) * kUnitsPerPixel));
    sources.push_back(cell);
  }
  if (missing != nullptr && cells.contains(0)) {
    const font::GridPlacement placement{float(missing->a), float(baseline), kUnitsPerPixel};
    out.notdef.outline = outlines.Trace(cells.at(0), placement);
    out.notdef.advance = uint16_t(std::max(0, (missing->a + missing->b + missing->c) * kUnitsPerPixel));
  }

  // The outlines, a share of the glyphs on each worker.
  {
    // Two jobs a worker in the queue at a time, so that how far it is can be told and a stop is soon heeded.
    const unsigned jobs = std::max(1u, work.options.jobs);
    WorkQueue queue(jobs, jobs * 2);
    for (size_t first = 0; first < out.glyphs.size() && !work.options.Stopped(); first += kGlyphsPerJob) {
      work.progress.Update(before + share * double(first) / double(out.glyphs.size()));
      queue.Submit([&, first] {
        const size_t last = std::min(out.glyphs.size(), first + kGlyphsPerJob);
        for (size_t k = first; k < last; ++k) {
          if (sources[k] == nullptr) continue;
          const AbcRecord& record = abc.records[out.glyphs[k].character - 1u];
          const font::GridPlacement placement{float(record.a), float(baseline), kUnitsPerPixel};
          out.glyphs[k].outline = outlines.Trace(*sources[k], placement);
        }
      }, 1);
    }
    queue.Wait();
  }
  if (work.options.Stopped()) {
    *why = "stopped";
    return std::nullopt;
  }
  Converted converted;
  converted.glyphs = uint32_t(out.glyphs.size());
  for (const font::TrueTypeGlyph& glyph : out.glyphs) converted.outlines += glyph.outline.contours.empty() ? 0 : 1;
  converted.font = font::WriteTrueType(out, why);
  if (converted.font.empty()) return std::nullopt;
  return converted;
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kFontCacheSbmConverter);
    return result;
  }
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("fontcachesbm: could not open the journal");
    return result;
  }
  uint32_t converted = 0, current = 0;
  const double share = 1.0 / double(std::max<size_t>(1, size_t(std::ranges::count(work.index.names(), kTypes[0], &GameName::type))));
  double before = 0.0;
  SharedOutlines outlines;
  for (const GameName& name : work.index.names()) {
    if (name.type != kTypes[0]) continue;
    if (work.options.Stopped()) break;
    work.progress.Update(before);
    const double font_before = std::exchange(before, before + share);
    std::string why;
    const std::optional<std::string> input = FontCacheSource(work.source, name.name, "eurobitmap", &why);
    const std::optional<std::string> abcInput = input ? FontCacheSource(work.source, name.name, "euroabc", &why) : std::nullopt;
    const std::optional<std::vector<uint8_t>> bytes = input ? work.source.ReadAll(*input) : std::nullopt;
    const std::optional<std::vector<uint8_t>> abcBytes = abcInput ? work.source.ReadAll(*abcInput) : std::nullopt;
    if (!bytes || !abcBytes) {
      result.problems.push_back(name.name + ": " + (!input || !abcInput ? why : (!bytes ? *input : *abcInput) + " is not in the source"));
      continue;
    }
    OutputRecord ttf;
    ttf.path = std::string(kFolder) + name.name + ".ttf";
    ttf.asset = name.name;
    ttf.input_file = *input;
    ttf.input_size = bytes->size();
    // The font is made from both files: either changing makes it again.
    const std::string hashes = HashText(bytes->data(), bytes->size()) + HashText(abcBytes->data(), abcBytes->size());
    ttf.input_hash = HashText(hashes.data(), hashes.size());
    if (WholeOutputCurrent(work, kFontCacheSbmConverter, ttf)) {
      result.outputs[ttf.path] = work.previous.at(ttf.path);
      ++current;
      continue;
    }
    const std::optional<Abc> abc = ReadAbc(*abcBytes, &why);
    const std::optional<Converted> font = abc ? ConvertSbm(*bytes, *abc, name.name, EmOf(work.source, name.name), outlines, work, font_before, share, &why) : std::nullopt;
    if (!font) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    ttf.facts = {{"asset", name.name}, {"file", *input}, {"abc", *abcInput}, {"glyphs", font->glyphs}, {"outlines", font->outlines}};
    if (!WriteWholeOutput(work, kFontCacheSbmConverter, ttf, font->font, journal, &why)) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    result.outputs[ttf.path] = ttf;
    ++converted;
  }
  journal.Close();
  if (work.options.Stopped()) return result;
  // What version 1 wrote (each strike's json and its pages, "<name>#pages"), which no output is now.
  uint32_t removed = 0;
  for (const auto& [path, record] : work.previous) {
    if (record.converter != kFontCacheSbmConverter.name || result.outputs.contains(path)) continue;
    std::error_code error;
    removed += std::filesystem::remove(work.content / path, error) ? 1 : 0;
  }
  if (removed > 0) result.summary.push_back(std::format("Font cache fonts: {} files of the strikes' old form removed", removed));
  result.summary.push_back(std::format("Font cache fonts: {} outputs installed, {} traced now, {} current from before, in {:.1f} s", result.outputs.size(), converted, current, std::chrono::duration<double>(Clock::now() - start).count()));
  return result;
}

}  // namespace

const Converter kFontCacheSbmConverter{
    .name = "fontcachesbm",
    .option = "fontcachesbm",
    .version = kVersion,
    .types = kTypes,
    .run = Run,
};

}  // namespace detip::install
