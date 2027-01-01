// The vincedata converter (docs/native_install.md 2.4 and 10.4, Vincedata): the 25 vincedata assets, each to
// content/vincedata/<name>.json. They are not in the pack: each is a file of Beta/vincedata/ the game opened by path,
// of three kinds told apart by their names:
//
//   aid_vincedata_pinata_fontcache_localisedini_<language>  metafont_<language>.ini, a language's meta font list
//   aid_vincedata_pinata_precache_<script>                  precache_<script>.ini, the characters put in the font
//                                                           cache at boot
//   aid_vincedata_pinata_themes_completedrecords            completedrecords.theme, the dashboard theme the game
//                                                           unlocks once Langston's computer records are complete
//
// A meta font list (ASCII, read by MetaFontCollection::Init, 82AD2360): comment lines starting with ';', then for each
// meta font a "[id]" line and five lines: the European face's ABC file and scale ("euroabc=GAME:\Beta\fontcacheabc\
// 02dd2188{1.0}"), its strike bitmap file ("eurobitmap=..."), the East Asian face's two ("eaabc", "eabitmap") and
// "offset=n". The json keeps the comments and each font by those keys, each file as the font cache asset installed from
// it (fontcache_files.h: the fontcacheabc and fontcachesbm asset whose language's list names that file):
//
//   {"asset": "aid_vincedata_pinata_fontcache_localisedini_english", "aid": "...", "kind": "metaFontList",
//    "comments": ["pinata english at 45"], "fonts": [{"id": 0, "euroabc": "aid_fontcacheabc_pinata_english",
//    "euroabcScale": 1.0, "eurobitmap": "aid_fontcachesbm_pinata_english", "eaabc": ..., "eaabcScale": 1.0,
//    "eabitmap": ..., "offset": 0}]}
//
// A pre cache list (read by appFontCachePreCache, 82211278) is UTF-16 big endian after a byte order mark; the json
// keeps its characters as one string, the mark left out: {"kind": "preCache", "characters": " ~!@#..."}.
//
// The theme is an Xbox 360 content package (STFS, "LIVE"): a header of metadata (the content type, the title, the
// name and description in each of the dashboard's languages, two 64 by 64 PNG thumbnails) and a file system holding
// the theme's files: DashStyle (a word), GuideTile.png and Wallpaper1 to Wallpaper4 (PNG files without their extension).
// The json keeps the metadata, and the images are written beside it as they are (they are PNG files already),
// content/vincedata/<name>/<file>.png:
//
//   {"kind": "theme", "contentType": 196608, "titleId": "4d53085f", "titleName": "...", "displayNames": [12],
//    "descriptions": [12], "thumbnail": "<name>/thumbnail.png", "titleThumbnail": "<name>/titlethumbnail.png",
//    "dashStyle": 0, "guideTile": "<name>/GuideTile.png", "wallpapers": ["<name>/Wallpaper1.png", ...]}
//
// Refused: a meta font list line out of that form, a file it names that no font cache asset is installed from, a pre
// cache list without its mark or with half a character or a lone surrogate, a package that is not a version 2 theme,
// a file of it the theme does not have, a file whose blocks are not in one run, an image that does not decode as a PNG.

#include <algorithm>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstring>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/fontcache_files.h"
#include "install/converters/record_fields.h"
#include "install/png.h"

namespace detip::install {

extern const Converter kVinceDataConverter;

namespace {

using Clock = std::chrono::steady_clock;
using fields::Json;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"vincedata"};
constexpr TypeNumber kTypeNumbers[] = {{"vincedata", 55}};  // "VinceData", index 55 of the Types table (game/asset/asset_type.cpp)
constexpr std::string_view kFolder = "vincedata/";
constexpr std::string_view kSourceFolder = "Beta/vincedata/";

constexpr std::string_view kMetaFontPrefix = "aid_vincedata_pinata_fontcache_localisedini_";
constexpr std::string_view kPreCachePrefix = "aid_vincedata_pinata_precache_";
constexpr std::string_view kThemeName = "aid_vincedata_pinata_themes_completedrecords";

// What one asset became: its json and the files written beside it.
struct Converted {
  std::string kind;
  std::vector<uint8_t> json;
  std::vector<CompanionFile> companions;
};

// ---- Meta font lists ----

// The font cache asset each font cache file is installed as ("Beta/fontcacheabc/02dd2188" to
// "aid_fontcacheabc_pinata_english"), from the meta font list of each asset's language.
std::map<std::string, std::string> FontCacheAssets(const WholeWork& work) {
  std::map<std::string, std::string> assets;
  for (const GameName& name : work.index.names()) {
    const std::string_view key = name.type == "fontcacheabc" ? "euroabc" : name.type == "fontcachesbm" ? "eurobitmap" : "";
    std::string why;
    if (key.empty()) continue;
    if (const std::optional<std::string> source = FontCacheSource(work.source, name.name, key, &why)) assets.emplace(*source, name.name);
  }
  return assets;
}

std::vector<std::string_view> Lines(std::string_view text) {
  std::vector<std::string_view> lines;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    std::string_view line = text.substr(at, end - at);
    if (line.ends_with('\r')) line.remove_suffix(1);
    lines.push_back(line);
    at = end + 1;
  }
  return lines;
}

// A "key=GAME:\...{scale}" line (the scale only where `scaled`): the file as the asset installed from it, and the scale.
bool ReadFileLine(std::string_view line, std::string_view key, bool scaled, const std::map<std::string, std::string>& assets, Json& font, std::string* why) {
  const std::string prefix = std::string(key) + "=GAME:\\";
  if (!line.starts_with(prefix)) {
    *why = std::format("\"{}\" is not a {} line", line, key);
    return false;
  }
  std::string_view path = line.substr(prefix.size());
  float scale = 1.0f;
  if (const size_t brace = path.find('{'); scaled && brace != std::string_view::npos) {
    const std::string_view number = path.substr(brace + 1, path.size() - brace - 2);
    const auto parsed = native::NumberFromChars(number.data(), number.data() + number.size(), scale);
    if (!path.ends_with('}') || parsed.ec != std::errc() || parsed.ptr != number.data() + number.size()) {
      *why = std::format("\"{}\" has no scale in braces", line);
      return false;
    }
    path = path.substr(0, brace);
  }
  std::string file(path);
  std::replace(file.begin(), file.end(), '\\', '/');
  const auto found = assets.find(file);
  if (found == assets.end()) {
    *why = std::format("{} names {}, which no font cache asset is installed from", key, file);
    return false;
  }
  font[std::string(key)] = found->second;
  if (scaled) font[std::string(key) + "Scale"] = fields::FloatJson(std::bit_cast<uint32_t>(scale));
  return true;
}

bool ConvertMetaFontList(const CaffOwner& owner, const std::vector<uint8_t>& bytes, const std::map<std::string, std::string>& assets, Converted& out, std::string* why) {
  if (!std::all_of(bytes.begin(), bytes.end(), [](uint8_t b) { return (b >= 0x20 && b < 0x7F) || b == '\r' || b == '\n'; })) {
    *why = "it is not ASCII text";
    return false;
  }
  const std::vector<std::string_view> lines = Lines(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
  Json comments = Json::array();
  std::vector<Json> fonts;
  for (size_t i = 0; i < lines.size(); ++i) {
    const std::string_view line = lines[i];
    if (line.empty()) continue;
    if (line.starts_with(';')) {
      std::string_view comment = line.substr(1);
      if (comment.starts_with(' ')) comment.remove_prefix(1);
      comments.push_back(std::string(comment));
      continue;
    }
    uint32_t id = 0;
    const auto parsed = std::from_chars(line.data() + 1, line.data() + line.size() - 1, id);
    if (!line.starts_with('[') || !line.ends_with(']') || parsed.ec != std::errc() || parsed.ptr != line.data() + line.size() - 1 || id > 255 || i + 5 >= lines.size()) {
      *why = std::format("line {}, \"{}\", is not a \"[id]\" line followed by a meta font's five lines", i + 1, line);
      return false;
    }
    Json font = {{"id", id}};
    if (!ReadFileLine(lines[i + 1], "euroabc", true, assets, font, why) || !ReadFileLine(lines[i + 2], "eurobitmap", false, assets, font, why) || !ReadFileLine(lines[i + 3], "eaabc", true, assets, font, why) || !ReadFileLine(lines[i + 4], "eabitmap", false, assets, font, why)) return false;
    const std::string_view offsetLine = lines[i + 5];
    int32_t offset = 0;
    const auto offsetParsed = std::from_chars(offsetLine.data() + std::min<size_t>(7, offsetLine.size()), offsetLine.data() + offsetLine.size(), offset);
    if (!offsetLine.starts_with("offset=") || offsetParsed.ec != std::errc() || offsetParsed.ptr != offsetLine.data() + offsetLine.size()) {
      *why = std::format("line {}, \"{}\", is not an offset line", i + 6, offsetLine);
      return false;
    }
    font["offset"] = offset;
    fonts.push_back(std::move(font));
    i += 5;
  }
  if (fonts.empty()) {
    *why = "it lists no meta font";
    return false;
  }
  out.kind = "metaFontList";
  out.json = fields::Document(owner, {{"kind", out.kind}, {"comments", comments}}, {{"fonts", fonts}});
  return true;
}

// ---- Pre cache lists ----

bool ConvertPreCache(const CaffOwner& owner, const std::vector<uint8_t>& bytes, Converted& out, std::string* why) {
  constexpr char16_t kByteOrderMark = 0xFEFF;
  if (bytes.size() < 2 || bytes.size() % 2 != 0 || LoadBigU16(bytes.data()) != kByteOrderMark) {
    *why = "it is not UTF-16 big endian after a byte order mark";
    return false;
  }
  std::string text;
  for (size_t at = 2; at < bytes.size(); at += 2) {
    uint32_t c = LoadBigU16(bytes.data() + at);
    if (c >= 0xD800 && c < 0xDC00 && at + 2 < bytes.size() && LoadBigU16(bytes.data() + at + 2) >= 0xDC00 && LoadBigU16(bytes.data() + at + 2) < 0xE000) {
      c = 0x10000 + ((c - 0xD800) << 10) + (LoadBigU16(bytes.data() + at + 2) - 0xDC00);
      at += 2;
    } else if (c >= 0xD800 && c < 0xE000) {
      *why = std::format("its character at byte {} is half of a surrogate pair", at);
      return false;
    }
    if (c < 0x80) {
      text += char(c);
    } else if (c < 0x800) {
      text += char(0xC0 | (c >> 6));
      text += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
      text += char(0xE0 | (c >> 12));
      text += char(0x80 | ((c >> 6) & 0x3F));
      text += char(0x80 | (c & 0x3F));
    } else {
      text += char(0xF0 | (c >> 18));
      text += char(0x80 | ((c >> 12) & 0x3F));
      text += char(0x80 | ((c >> 6) & 0x3F));
      text += char(0x80 | (c & 0x3F));
    }
  }
  out.kind = "preCache";
  out.json = fields::Document(owner, {{"kind", out.kind}, {"characters", text}}, {});
  return true;
}

// ---- The theme package ----

// The STFS header of a version 2 content package (the offsets every LIVE package has).
constexpr char kPackageMagic[] = "LIVE";
constexpr uint32_t kHeaderSize = 0x340, kContentType = 0x344, kMetadataVersion = 0x348, kTitleId = 0x360;
constexpr uint32_t kVolumeDescriptor = 0x379, kDisplayNames = 0x411, kDescriptions = 0xD11, kTitleName = 0x1691;
constexpr uint32_t kThumbnailSize = 0x1712, kTitleThumbnailSize = 0x1716, kThumbnail = 0x171A, kTitleThumbnail = 0x571A;
constexpr uint32_t kMoreDisplayNames = 0x541A, kMoreDescriptions = 0x941A;
constexpr uint32_t kLocales = 9, kMoreLocales = 3, kLocaleBytes = 0x100, kTitleNameBytes = 0x80, kThumbnailRoom = 0x3D00;
constexpr uint32_t kThemeContentType = 0x00030000;
constexpr uint32_t kBlockBytes = 0x1000, kBlocksPerHashTable = 0xAA, kEntryBytes = 0x40;
constexpr uint8_t kEntryContiguous = 0x40, kEntryNameLength = 0x3F;

// A UTF-16 big endian text of a fixed field, to its first zero, as UTF-8.
std::string Utf16Field(std::span<const uint8_t> bytes) {
  std::string text;
  for (size_t at = 0; at + 1 < bytes.size(); at += 2) {
    const uint32_t c = LoadBigU16(bytes.data() + at);
    if (c == 0) break;
    if (c < 0x80) {
      text += char(c);
    } else if (c < 0x800) {
      text += char(0xC0 | (c >> 6));
      text += char(0x80 | (c & 0x3F));
    } else {
      text += char(0xE0 | (c >> 12));
      text += char(0x80 | ((c >> 6) & 0x3F));
      text += char(0x80 | (c & 0x3F));
    }
  }
  return text;
}

class Package {
 public:
  explicit Package(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}

  bool Open(std::string* why) {
    if (bytes_.size() < kThumbnail || std::memcmp(bytes_.data(), kPackageMagic, 4) != 0 || U32(kMetadataVersion) != 2 || U32(kContentType) != kThemeContentType) {
      *why = "it is not a version 2 content package holding a theme";
      return false;
    }
    // The volume descriptor: the file table's block count (16 bits) and first block (24 bits), little endian.
    tableBlocks_ = bytes_[kVolumeDescriptor + 3] | (bytes_[kVolumeDescriptor + 4] << 8);
    tableBlock_ = bytes_[kVolumeDescriptor + 5] | (bytes_[kVolumeDescriptor + 6] << 8) | (bytes_[kVolumeDescriptor + 7] << 16);
    // The data blocks start a block past the first hash table, which starts at the header's end rounded to a block.
    dataStart_ = ((U32(kHeaderSize) + kBlockBytes - 1) & ~(kBlockBytes - 1)) + kBlockBytes;
    return true;
  }

  uint32_t U32(uint32_t at) const { return LoadBigU32(bytes_.data() + at); }

  // A data block's offset: a hash table every 170 blocks, the first after the first table's 170.
  uint64_t BlockOffset(uint32_t block) const { return dataStart_ + uint64_t(block + (block >= kBlocksPerHashTable ? block / kBlocksPerHashTable + 1 : 0)) * kBlockBytes; }

  // A file of `blocks` blocks in one run from `start`, `size` bytes; none past the package.
  std::optional<std::vector<uint8_t>> ReadRun(uint32_t start, uint32_t blocks, uint32_t size) const {
    std::vector<uint8_t> out;
    for (uint32_t b = 0; b < blocks && out.size() < size; ++b) {
      const uint64_t at = BlockOffset(start + b);
      if (at + kBlockBytes > bytes_.size()) return std::nullopt;
      const size_t take = std::min<size_t>(kBlockBytes, size - out.size());
      out.insert(out.end(), bytes_.begin() + at, bytes_.begin() + at + take);
    }
    if (out.size() != size) return std::nullopt;
    return out;
  }

  struct Entry {
    std::string name;
    uint8_t flags = 0;
    uint32_t blocks = 0;
    uint32_t start = 0;
    uint32_t size = 0;
  };

  std::optional<std::vector<Entry>> Files() const {
    const std::optional<std::vector<uint8_t>> table = ReadRun(tableBlock_, tableBlocks_, tableBlocks_ * kBlockBytes);
    if (!table) return std::nullopt;
    std::vector<Entry> entries;
    for (size_t at = 0; at + kEntryBytes <= table->size(); at += kEntryBytes) {
      const uint8_t* e = table->data() + at;
      if (e[0] == 0) break;
      Entry entry;
      entry.flags = e[0x28];
      entry.name.assign(reinterpret_cast<const char*>(e), e[0x28] & kEntryNameLength);
      entry.blocks = e[0x29] | (e[0x2A] << 8) | (e[0x2B] << 16);
      entry.start = e[0x2F] | (e[0x30] << 8) | (e[0x31] << 16);
      entry.size = LoadBigU32(e + 0x34);
      entries.push_back(std::move(entry));
    }
    return entries;
  }

  std::span<const uint8_t> Span(uint32_t at, uint32_t bytes) const { return std::span(bytes_).subspan(at, bytes); }

 private:
  const std::vector<uint8_t>& bytes_;
  uint32_t tableBlocks_ = 0;
  uint32_t tableBlock_ = 0;
  uint64_t dataStart_ = 0;
};

// An image of the package, checked to decode as a PNG, written beside the json; its path from the json's folder.
bool AddImage(std::string_view asset, std::string_view file, std::span<const uint8_t> png, Converted& out, std::string* why) {
  std::string problem;
  if (!DecodePng(png, &problem)) {
    *why = std::format("{} is not a PNG this reads: {}", file, problem);
    return false;
  }
  out.companions.push_back({std::format("{}{}/{}", kFolder, asset, file), std::vector<uint8_t>(png.begin(), png.end())});
  return true;
}

bool ConvertTheme(const CaffOwner& owner, const std::vector<uint8_t>& bytes, Converted& out, std::string* why) {
  const std::string_view asset = owner.name;
  Package package(bytes);
  if (!package.Open(why)) return false;
  Json head = {{"kind", "theme"}, {"contentType", package.U32(kContentType)}, {"titleId", std::format("{:08x}", package.U32(kTitleId))}, {"titleName", Utf16Field(package.Span(kTitleName, kTitleNameBytes))}};
  Json names = Json::array(), descriptions = Json::array();
  for (uint32_t i = 0; i < kLocales; ++i) {
    names.push_back(Utf16Field(package.Span(kDisplayNames + i * kLocaleBytes, kLocaleBytes)));
    descriptions.push_back(Utf16Field(package.Span(kDescriptions + i * kLocaleBytes, kLocaleBytes)));
  }
  for (uint32_t i = 0; i < kMoreLocales; ++i) {
    names.push_back(Utf16Field(package.Span(kMoreDisplayNames + i * kLocaleBytes, kLocaleBytes)));
    descriptions.push_back(Utf16Field(package.Span(kMoreDescriptions + i * kLocaleBytes, kLocaleBytes)));
  }
  head["displayNames"] = names;
  head["descriptions"] = descriptions;

  const uint32_t thumbnail = package.U32(kThumbnailSize), titleThumbnail = package.U32(kTitleThumbnailSize);
  if (thumbnail > kThumbnailRoom || titleThumbnail > kThumbnailRoom) {
    *why = "its thumbnails do not fit their room in the header";
    return false;
  }
  if (!AddImage(asset, "thumbnail.png", package.Span(kThumbnail, thumbnail), out, why) || !AddImage(asset, "titlethumbnail.png", package.Span(kTitleThumbnail, titleThumbnail), out, why)) return false;
  head["thumbnail"] = std::format("{}/thumbnail.png", asset);
  head["titleThumbnail"] = std::format("{}/titlethumbnail.png", asset);

  const std::optional<std::vector<Package::Entry>> files = package.Files();
  if (!files) {
    *why = "its file table runs past the package";
    return false;
  }
  Json wallpapers = Json::array();
  bool dashStyle = false, guideTile = false;
  for (const Package::Entry& entry : *files) {
    if ((entry.flags & kEntryContiguous) == 0) {
      *why = std::format("its file {} is not in one run of blocks", entry.name);
      return false;
    }
    const std::optional<std::vector<uint8_t>> data = package.ReadRun(entry.start, entry.blocks, entry.size);
    if (!data) {
      *why = std::format("its file {} runs past the package", entry.name);
      return false;
    }
    if (entry.name == "DashStyle" && data->size() == 4) {
      head["dashStyle"] = LoadBigU32(data->data());
      dashStyle = true;
    } else if (entry.name == "GuideTile.png") {
      if (!AddImage(asset, entry.name, *data, out, why)) return false;
      head["guideTile"] = std::format("{}/{}", asset, entry.name);
      guideTile = true;
    } else if (entry.name.starts_with("Wallpaper") && entry.name.size() == 10 && entry.name[9] >= '1' && entry.name[9] <= '9') {
      const std::string file = entry.name + ".png";
      if (!AddImage(asset, file, *data, out, why)) return false;
      wallpapers.push_back(std::format("{}/{}", asset, file));
    } else {
      *why = std::format("its file {} ({} bytes) is not one a theme has", entry.name, entry.size);
      return false;
    }
  }
  if (!dashStyle || !guideTile || wallpapers.empty()) {
    *why = "it lacks its DashStyle, its GuideTile.png or a wallpaper";
    return false;
  }
  head["wallpapers"] = wallpapers;
  out.kind = "theme";
  out.json = fields::Document(owner, head, {});
  return true;
}

// ---- The run ----

// The source file of an asset, by the kind its name tells; none for a name of no kind this knows.
std::optional<std::string> SourceOf(std::string_view name) {
  if (name.starts_with(kMetaFontPrefix)) return std::format("{}metafont_{}.ini", kSourceFolder, name.substr(kMetaFontPrefix.size()));
  if (name.starts_with(kPreCachePrefix)) return std::format("{}precache_{}.ini", kSourceFolder, name.substr(kPreCachePrefix.size()));
  if (name == kThemeName) return std::format("{}completedrecords.theme", kSourceFolder);
  return std::nullopt;
}

WholeResult Run(const WholeWork& work) {
  WholeResult result;
  const auto start = Clock::now();
  if (!work.run) {
    result.outputs = WholeOutputsInPlace(work, kVinceDataConverter);
    return result;
  }
  Journal journal;
  if (!journal.Open(work.content)) {
    result.problems.push_back("vincedata: could not open the journal");
    return result;
  }
  const std::map<std::string, std::string> fontCacheAssets = FontCacheAssets(work);
  std::map<std::string, uint32_t> kinds;
  uint32_t converted = 0, current = 0;
  for (const GameName& name : work.index.names()) {
    if (name.type != kTypes[0]) continue;
    const std::optional<std::string> input = SourceOf(name.name);
    const std::optional<std::vector<uint8_t>> bytes = input ? work.source.ReadAll(*input) : std::nullopt;
    if (!bytes) {
      result.problems.push_back(name.name + ": " + (input ? *input + " is not in the source" : "not a vincedata asset of a kind this knows"));
      continue;
    }
    OutputRecord record;
    record.path = std::string(kFolder) + name.name + ".json";
    record.asset = name.name;
    record.input_file = *input;
    record.input_size = bytes->size();
    record.input_hash = HashText(bytes->data(), bytes->size());
    if (WholeOutputCurrent(work, kVinceDataConverter, record)) {
      result.outputs[record.path] = work.previous.at(record.path);
      ++kinds[work.previous.at(record.path).facts.value("kind", "")];
      ++current;
      continue;
    }
    const std::optional<uint64_t> aid = work.index.AidOf(name);
    const CaffOwner owner{name.name, name.type, aid ? std::format("{:016x}", *aid) : std::string()};
    Converted out;
    std::string why;
    const bool ok = name.name.starts_with(kMetaFontPrefix) ? ConvertMetaFontList(owner, *bytes, fontCacheAssets, out, &why) : name.name.starts_with(kPreCachePrefix) ? ConvertPreCache(owner, *bytes, out, &why) : ConvertTheme(owner, *bytes, out, &why);
    if (!ok) {
      result.problems.push_back(std::format("{}: {}", name.name, why));
      continue;
    }
    record.facts = {{"asset", name.name}, {"kind", out.kind}, {"file", *input}, {"images", out.companions.size()}};
    if (!WriteWholeOutput(work, kVinceDataConverter, record, out.json, journal, &why, out.companions)) {
      result.problems.push_back(name.name + ": " + why);
      continue;
    }
    result.outputs[record.path] = record;
    ++kinds[out.kind];
    ++converted;
  }
  journal.Close();
  result.summary.push_back(std::format("Vincedata: {} installed ({} meta font lists, {} pre cache lists, {} themes), {} converted now, {} current from before, in {:.1f} s", result.outputs.size(), kinds["metaFontList"], kinds["preCache"], kinds["theme"], converted, current, std::chrono::duration<double>(Clock::now() - start).count()));
  return result;
}

std::vector<std::string> Columns() { return {"asset", "kind", "file", "images"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("kind", ""), facts.value("file", ""), std::to_string(facts.value("images", 0))}; }

}  // namespace

const Converter kVinceDataConverter{
    .name = "vincedata",
    .option = "vincedata",
    .version = kVersion,
    .types = kTypes,
    .type_numbers = kTypeNumbers,
    .run = Run,
    .facts_table = {"vincedata.csv", Columns, Row},
};

}  // namespace detip::install
