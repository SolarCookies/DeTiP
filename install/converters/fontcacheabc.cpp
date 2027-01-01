// The fontcacheabc converter (docs/native_install.md 2.8): the font cache's 4 ABC metrics files,
// aid_fontcacheabc_pinata_<english, japanese, korean, tradchinese>, each to one json file,
// content/fontcacheabc/<name>.json. They are not in the pack: each is a file of Beta/fontcacheabc/ that its language's
// meta font list names (fontcache_files.h). The game's font cache (MetaFontCollection::RegisterFont, 82AD2048) reads it
// into a FontInfo and looks every character's ABCInfo up in it (CFontCache::GetABCInfo, 82AD0EA8).
//
// The file (docs/re/ui_style.md 2.1): five bytes, then a zlib stream of 65535 ABCInfo records of 8 bytes, record i for
// character i + 1. The head's bytes, as FontInfo keeps them (the beta PDB's names): +0 the version, 1; +1 a 1 nothing
// reads (unknown01); +2 cFontHeight, the line height in pixels; +3 ucBitPerPixel; +4 ucXuiPointHeight, the em size the
// metrics are scaled by. An ABCInfo (big endian): dwOffset, the offset of the character's glyph in the strike bitmap
// file (0: the font lacks it), cIndex, and the signed widths cA, cB, cC. The json keeps the head by those names and
// every record that is not all zero, by character:
//
//   {"asset": "aid_fontcacheabc_pinata_english", "file": "Beta/fontcacheabc/02dd2188", "version": 1, "unknown01": 1,
//    "cFontHeight": 47, "ucBitPerPixel": 4, "ucXuiPointHeight": 34, "characters": [
//    {"char": 32, "dwOffset": 0, "cIndex": 0, "cA": 0, "cB": 1, "cC": 10}, ...]}
//
// The converter refuses a file whose version is not 1 or whose stream does not inflate to exactly 65535 records.

#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <miniz.h>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/fontcache_files.h"

namespace detip::install {

extern const Converter kFontCacheAbcConverter;

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"fontcacheabc"};
constexpr std::string_view kFolder = "fontcacheabc/";
constexpr uint32_t kHeadBytes = 5;
constexpr uint32_t kRecords = 65535;
constexpr uint32_t kRecordBytes = 8;
constexpr uint8_t kFileVersion = 1;

// The json of one ABC file; empty, with *why, when it is not one.
std::string ConvertAbc(const std::vector<uint8_t>& file, const std::string& asset, const std::string& input, uint32_t* characters, std::string* why) {
  if (file.size() <= kHeadBytes || file[0] != kFileVersion) {
    *why = std::format("not an ABC file of version {}", kFileVersion);
    return {};
  }
  std::vector<uint8_t> records(size_t(kRecords) * kRecordBytes);
  mz_ulong length = mz_ulong(records.size());
  if (mz_uncompress(records.data(), &length, file.data() + kHeadBytes, mz_ulong(file.size() - kHeadBytes)) != MZ_OK || length != records.size()) {
    *why = std::format("its stream does not inflate to {} records", kRecords);
    return {};
  }
  std::string text = std::format("{{\n \"asset\": {},\n \"file\": {},\n \"version\": {},\n \"unknown01\": {},\n \"cFontHeight\": {},\n \"ucBitPerPixel\": {},\n \"ucXuiPointHeight\": {},\n \"characters\": [", nlohmann::json(asset).dump(), nlohmann::json(input).dump(), file[0], file[1], file[2], file[3], file[4]);
  *characters = 0;
  for (uint32_t i = 0; i < kRecords; ++i) {
    const uint8_t* record = records.data() + size_t(i) * kRecordBytes;
    bool empty = true;
    for (uint32_t b = 0; b < kRecordBytes; ++b) empty = empty && record[b] == 0;
    if (empty) continue;
    text += std::format("{}\n  {{\"char\": {}, \"dwOffset\": {}, \"cIndex\": {}, \"cA\": {}, \"cB\": {}, \"cC\": {}}}", *characters == 0 ? "" : ",", i + 1, LoadBigU32(record), record[4], int8_t(record[5]), int8_t(record[6]), int8_t(record[7]));
    ++*characters;
  }
  text += "\n ]\n}\n";
  return text;
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kFontCacheAbcConverter);
    return result;
  }
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("fontcacheabc: could not open the journal");
    return result;
  }
  uint32_t converted = 0, current = 0;
  for (const GameName& name : work.index.names()) {
    if (name.type != kTypes[0]) continue;
    std::string why;
    const std::optional<std::string> input = FontCacheSource(work.source, name.name, "euroabc", &why);
    const std::optional<std::vector<uint8_t>> bytes = input ? work.source.ReadAll(*input) : std::nullopt;
    if (!bytes) {
      result.problems.push_back(name.name + ": " + (input ? *input + " is not in the source" : why));
      continue;
    }
    OutputRecord record;
    record.path = std::string(kFolder) + name.name + ".json";
    record.asset = name.name;
    record.input_file = *input;
    record.input_size = bytes->size();
    record.input_hash = HashText(bytes->data(), bytes->size());
    if (WholeOutputCurrent(work, kFontCacheAbcConverter, record)) {
      result.outputs[record.path] = work.previous.at(record.path);
      ++current;
      continue;
    }
    uint32_t characters = 0;
    const std::string json = ConvertAbc(*bytes, name.name, *input, &characters, &why);
    if (json.empty()) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    record.facts = {{"asset", name.name}, {"file", *input}, {"characters", characters}};
    if (!WriteWholeOutput(work, kFontCacheAbcConverter, record, std::span(reinterpret_cast<const uint8_t*>(json.data()), json.size()), journal, &why)) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    result.outputs[record.path] = record;
    ++converted;
  }
  journal.Close();
  result.summary.push_back(std::format("Font cache ABC files: {} installed, {} converted now, {} current from before, in {:.1f} s", result.outputs.size(), converted, current, std::chrono::duration<double>(Clock::now() - start).count()));
  return result;
}

}  // namespace

const Converter kFontCacheAbcConverter{
    .name = "fontcacheabc",
    .option = "fontcacheabc",
    .version = kVersion,
    .types = kTypes,
    .run = Run,
};

}  // namespace detip::install
