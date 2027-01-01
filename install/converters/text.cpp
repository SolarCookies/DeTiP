// The text converter (docs/native_install.md 2.4, texts): the game's texts, one .bnl bundle per language under
// Beta/bundles, to one csv per language, content/texts/<language>.csv, with the columns asset, id, key, text. A whole
// converter: the bundles are caffs of their own beside the pack, so it reads them itself.
//
// A bundle is one caff holding every aid_loctext_* asset (3,960 in the retail build, the same assets in the same order
// in every language). Each asset's .data is a dbLoctext_s and an LBSL blob (docs/game_assets.md, MeExtractModels
// loctext.h), big endian except where it says:
//
//   +0  blob*        the LBSL blob, further on in the same .data
//   +4  collision*   the collision table, null when the asset has none
//   +8  u16 count    its entries
//   collision table  count x {char* key, u16 hash, u16 id}, then the keys
//   LBSL blob        "LBSL", u32 0x1C, u32 4, u32 section[4] (offsets from the blob)
//     section 0      u32 size, u32 count, count + 1 x {u16 id, u32 offset in chars} packed (the last a terminator, id
//                    0xFFFF, its offset never read), then the UTF-16 strings, each ending in a NUL, then two bytes more
//     section 1      little endian: u32 size, u32 count, count x {u16 id, u16 order, u32 key offset}, then the keys
//     sections 2, 3  little endian tool data (recording notes, an id list), which the game never reads
//
// The game finds a line by its key (locTextGetText): the id is the key's 16 bit hash (h * 33 + c), unless the key is in
// the asset's collision table, which gives the id of a key whose hash another key of the asset has too. So a line is
// fully described by its asset, id, key and text, which is what the csv keeps: the strings in UTF-8, the ids as four
// hex digits, the lines of an asset in id order (the order the game binary searches), the assets in the bundle's order.
// The collision table is not installed: it is exactly the keys whose id is not their hash, in id order, which the
// converter checks for every asset and the loader (assets/loaders/loctext.cpp) makes again.
//
// Every language is installed whichever the player speaks (decision 6.2.2); the manifest lists them under "texts".
// index.csv gets the loctext assets' aids (type number 16 of the Types table) and lists the English US texts, the
// game's own fallback language, as each one's file.

#include <chrono>
#include <cstring>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/csv.h"

namespace detip::install {

extern const Converter kTextConverter;

namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"loctext"};
constexpr TypeNumber kTypeNumbers[] = {{"loctext", 16}};  // "Loctext", index 16 of the Types table (game/asset/asset_type.cpp)

// The languages the game has texts in (locMainSetLanguage's table, game/loc/loc_main.cpp), as their bundles are named,
// and the one it falls back to.
constexpr std::string_view kLanguages[] = {"dutch", "english", "englishus", "french", "german", "italian", "japanese", "korean", "latamspanish", "spanish", "tradchinese"};
constexpr std::string_view kFallbackLanguage = "englishus";

constexpr std::string_view kBundleFolder = "Beta/bundles/";
constexpr std::string_view kTextsFolder = "texts/";
const std::vector<std::string> kColumns = {"asset", "id", "key", "text"};

// The dbLoctext_s and its LBSL blob.
constexpr uint32_t kBlobPointer = 0;
constexpr uint32_t kCollisionPointer = 4;
constexpr uint32_t kCollisionCount = 8;
constexpr uint32_t kCollisionBytes = 8;  // {key*, u16 hash, u16 id}
constexpr std::string_view kBlobMagic = "LBSL";
constexpr uint32_t kBlobStrings = 12;  // the blob's section 0 offset
constexpr uint32_t kBlobKeys = 16;     // the blob's section 1 offset
constexpr uint32_t kEntryBytes = 6;    // {u16 id, u32 offset}
constexpr uint32_t kKeyEntryBytes = 8;  // {u16 id, u16 order, u32 offset}, little endian

uint16_t LittleU16(std::span<const uint8_t> bytes, size_t at) { return at + 2 <= bytes.size() ? uint16_t(bytes[at] | (bytes[at + 1] << 8)) : 0; }
uint32_t LittleU32(std::span<const uint8_t> bytes, size_t at) { return at + 4 <= bytes.size() ? uint32_t(bytes[at]) | (uint32_t(bytes[at + 1]) << 8) | (uint32_t(bytes[at + 2]) << 16) | (uint32_t(bytes[at + 3]) << 24) : 0; }

// locTextGetText's hash of a key: h * 33 + c over its characters, each a signed byte, kept to 16 bits.
uint16_t KeyHash(std::string_view key) {
  uint16_t hash = 0;
  for (const char c : key) hash = uint16_t(hash * 33u + uint16_t(int16_t(static_cast<signed char>(c))));
  return hash;
}

void AppendUtf8(std::string& out, uint32_t c) {
  if (c < 0x80) {
    out += char(c);
  } else if (c < 0x800) {
    out += char(0xC0 | (c >> 6));
    out += char(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += char(0xE0 | (c >> 12));
    out += char(0x80 | ((c >> 6) & 0x3F));
    out += char(0x80 | (c & 0x3F));
  } else {
    out += char(0xF0 | (c >> 18));
    out += char(0x80 | ((c >> 12) & 0x3F));
    out += char(0x80 | ((c >> 6) & 0x3F));
    out += char(0x80 | (c & 0x3F));
  }
}

// The UTF-16 big endian string at `at` of the blob, up to its NUL, as UTF-8. None when it runs off the blob or holds an
// unpaired surrogate, which UTF-8 cannot carry.
std::optional<std::string> StringAt(std::span<const uint8_t> blob, size_t at) {
  std::string out;
  for (;; at += 2) {
    if (at + 2 > blob.size()) return std::nullopt;
    uint32_t c = LoadBigU16(blob.data() + at);
    if (c == 0) return out;
    if (c >= 0xDC00 && c < 0xE000) return std::nullopt;
    if (c >= 0xD800 && c < 0xDC00) {
      if (at + 4 > blob.size()) return std::nullopt;
      const uint32_t low = LoadBigU16(blob.data() + at + 2);
      if (low < 0xDC00 || low >= 0xE000) return std::nullopt;
      c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
      at += 2;
    }
    AppendUtf8(out, c);
  }
}

struct Line {
  uint16_t id = 0;
  std::string key;
  std::string text;
};

struct Collision {
  std::string key;
  uint16_t hash = 0;
  uint16_t id = 0;
  bool operator==(const Collision&) const = default;
};

// What a bundle gave, for the facts and the summary.
struct BundleCounts {
  uint32_t assets = 0;
  uint32_t lines = 0;
  uint32_t collisions = 0;
};

// One asset's lines, in the blob's (id) order, each with its key; empty with *why when the asset does not read as a
// loctext asset or its collision table is not the one its keys make.
std::vector<Line> ReadAsset(const AssetReader& reader, uint32_t& collisions, std::string* why) {
  const std::optional<uint32_t> blob_at = reader.DataPointer(kBlobPointer);
  if (!blob_at || *blob_at >= reader.data().size()) {
    *why = "its blob pointer does not point into its data";
    return {};
  }
  const std::span<const uint8_t> blob = reader.data().subspan(*blob_at);
  if (blob.size() < kBlobKeys + 4 || std::string_view(reinterpret_cast<const char*>(blob.data()), 4) != kBlobMagic) {
    *why = "it has no LBSL blob";
    return {};
  }
  const uint32_t strings = LoadBigU32(blob.data() + kBlobStrings);
  const uint32_t keys = LoadBigU32(blob.data() + kBlobKeys);
  if (uint64_t(strings) + 8 > blob.size()) {
    *why = "its strings section is past its end";
    return {};
  }
  const uint32_t count = LoadBigU32(blob.data() + strings + 4);
  const uint64_t entries = uint64_t(strings) + 8;
  const uint64_t text = entries + uint64_t(kEntryBytes) * (uint64_t(count) + 1);
  if (text > blob.size()) {
    *why = "its string entries run past its end";
    return {};
  }
  std::vector<Line> lines(count);
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t* entry = blob.data() + entries + uint64_t(kEntryBytes) * i;
    lines[i].id = LoadBigU16(entry);
    std::optional<std::string> line = StringAt(blob, size_t(text + 2 * uint64_t(LoadBigU32(entry + 2))));
    if (!line) {
      *why = std::format("its string {:04x} runs past its end or is not valid UTF-16", lines[i].id);
      return {};
    }
    lines[i].text = std::move(*line);
    if (i > 0 && lines[i].id <= lines[i - 1].id) {
      *why = std::format("its ids are not in order ({:04x} after {:04x})", lines[i].id, lines[i - 1].id);
      return {};
    }
  }

  // The keys (section 1, little endian), by id.
  if (count > 0 && (keys == 0 || uint64_t(keys) + 8 > blob.size())) {
    *why = "it has no keys section";
    return {};
  }
  const uint32_t named = count > 0 ? LittleU32(blob, keys + 4) : 0;
  const uint64_t names = uint64_t(keys) + 8 + uint64_t(kKeyEntryBytes) * named;
  for (uint32_t i = 0; i < named; ++i) {
    const uint64_t entry = uint64_t(keys) + 8 + uint64_t(kKeyEntryBytes) * i;
    const uint64_t at = names + LittleU32(blob, size_t(entry + 4));
    if (at >= blob.size()) continue;
    const uint16_t id = LittleU16(blob, size_t(entry));
    const char* start = reinterpret_cast<const char*>(blob.data() + at);
    const std::string key(start, strnlen(start, blob.size() - size_t(at)));
    for (Line& line : lines) {
      if (line.id == id) line.key = key;
    }
  }
  for (const Line& line : lines) {
    if (line.key.empty()) {
      *why = std::format("its line {:04x} has no key", line.id);
      return {};
    }
  }

  // The collision table, against the one the loader makes from the keys: every key whose id is not its hash, in id
  // order (the lines' order).
  std::vector<Collision> stored;
  const std::optional<uint32_t> table = reader.DataPointer(kCollisionPointer);
  const uint16_t entries_stored = reader.U16(kCollisionCount);
  for (uint32_t i = 0; table && i < entries_stored; ++i) {
    const uint32_t entry = *table + kCollisionBytes * i;
    stored.push_back({reader.StringAt(entry), reader.U16(entry + 4), reader.U16(entry + 6)});
  }
  std::vector<Collision> made;
  for (const Line& line : lines) {
    const uint16_t hash = KeyHash(line.key);
    if (hash != line.id) made.push_back({line.key, hash, line.id});
  }
  if (stored != made) {
    *why = std::format("its collision table ({} keys) is not the one its keys make ({} keys)", stored.size(), made.size());
    return {};
  }
  collisions = uint32_t(made.size());
  return lines;
}

// A language's bundle as its csv; empty with *why when the bundle cannot be read.
std::string ConvertBundle(std::span<const uint8_t> bytes, BundleCounts& counts, std::string* why) {
  const std::optional<Caff> caff = ReadCaff(bytes, why);
  if (!caff) return {};
  std::string csv = "\xEF\xBB\xBF";
  auto row = [&csv](std::initializer_list<std::string_view> fields) {
    bool first = true;
    for (const std::string_view field : fields) {
      if (!first) csv += ',';
      csv += CsvField(field);
      first = false;
    }
    csv += "\r\n";
  };
  row({kColumns[0], kColumns[1], kColumns[2], kColumns[3]});
  for (uint32_t i = 0; i < caff->assets.size(); ++i) {
    const std::string& name = caff->assets[i].tag.name;
    uint32_t collisions = 0;
    std::string problem;
    const std::vector<Line> lines = ReadAsset(AssetReader(*caff, i), collisions, &problem);
    if (!problem.empty()) {
      *why = name + ": " + problem;
      return {};
    }
    // An asset with no lines would vanish from the csv, so it keeps one row with only its name (none in retail).
    if (lines.empty()) row({name, "", "", ""});
    for (const Line& line : lines) row({name, std::format("{:04x}", line.id), line.key, line.text});
    ++counts.assets;
    counts.lines += uint32_t(lines.size());
    counts.collisions += collisions;
  }
  return csv;
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kTextConverter);
  } else {
    Journal journal;
    if (!journal.Open(work.content)) {
      result.problems.push_back("texts: could not open the journal");
      return result;
    }
    uint32_t converted = 0, current = 0;
    BundleCounts language_counts;
    for (const std::string_view language : kLanguages) {
      const std::string input = std::string(kBundleFolder) + std::string(language) + ".bnl";
      const std::optional<std::vector<uint8_t>> bytes = work.source.ReadAll(input);
      if (!bytes) {
        result.problems.push_back(input + ": not in the source");
        continue;
      }
      OutputRecord record;
      record.path = std::string(kTextsFolder) + std::string(language) + ".csv";
      record.asset = std::string(language) + ".bnl";
      record.input_file = input;
      record.input_size = bytes->size();
      record.input_hash = HashText(bytes->data(), bytes->size());
      if (WholeOutputCurrent(work, kTextConverter, record)) {
        result.outputs[record.path] = work.previous.at(record.path);
        ++current;
        continue;
      }
      BundleCounts counts;
      std::string why;
      const std::string csv = ConvertBundle(*bytes, counts, &why);
      if (csv.empty()) {
        result.problems.push_back(input + ": " + why);
        continue;
      }
      record.facts = {{"language", language}, {"assets", counts.assets}, {"lines", counts.lines}, {"collisions", counts.collisions}};
      if (!WriteWholeOutput(work, kTextConverter, record, std::span(reinterpret_cast<const uint8_t*>(csv.data()), csv.size()), journal, &why)) {
        result.problems.push_back(input + ": " + why);
        continue;
      }
      result.outputs[record.path] = record;
      language_counts = counts;
      ++converted;
    }
    journal.Close();
    std::string each;
    if (converted > 0) each = std::format("; {} assets, {} lines and {} collision keys a language", language_counts.assets, language_counts.lines, language_counts.collisions);
    result.summary.push_back(std::format("Texts: {} of {} languages installed, {} converted now, {} current from before{}, in {:.1f} s", result.outputs.size(), std::size(kLanguages), converted, current, each, std::chrono::duration<double>(Clock::now() - start).count()));
  }

  // index.csv lists the fallback language's texts as every loctext asset's file.
  const std::string fallback = std::string(kTextsFolder) + std::string(kFallbackLanguage) + ".csv";
  if (result.outputs.contains(fallback)) {
    for (const GameName& name : work.index.names()) {
      if (name.type == kTypes[0]) result.asset_files[name.name] = fallback;
    }
  }
  return result;
}

}  // namespace

const Converter kTextConverter{
    .name = "text",
    .option = "texts",
    .version = kVersion,
    .types = kTypes,
    .type_numbers = kTypeNumbers,
    .languages = "texts",
    .run = Run,
};

}  // namespace detip::install
