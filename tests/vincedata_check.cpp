// vincedata_check: the installed vincedata assets, as the vincedata loader gives them to the game (the native records
// fontcache::fontcacheMetaFontList_s, fontcachePreCacheList_s and the challenges' entitySceneControlPinataChallengesTheme_s),
// against the game's own files in Beta/vincedata/ (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/vincedata.cpp, the loader assets/loaders/vincedata.cpp).
//
//   A meta font list (metafont_<language>.ini), read as MetaFontCollection::Init reads its lines: every "[id]" and the
//   five lines after it, the two faces' ABC file, scale and strike bitmap file and the offset. Each file is compared as
//   the font cache asset installed from it (the "file" its installed json names).
//   A pre cache list (precache_<script>.ini), UTF-16 big endian: every character after the byte order mark, in order.
//   The theme (completedrecords.theme, an STFS package): the content type, title id and title name, the 12 display
//   names and descriptions of the header, and every image byte for byte against the package's (the two thumbnails of
//   the header, the GuideTile.png and wallpapers of its file table), and the DashStyle word.
//
// Usage: vincedata_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no vincedata assets.

#include <algorithm>
#include <bit>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"
#include "game/fontcache/fontcache_files_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderVincedata;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace fc = detip::native::fontcache;
using native::entity::scenecontrol::entitySceneControlPinataChallengesTheme_s;

constexpr int kSkipped = 77;

struct Compare {
  tests::Failures& failures;
  const char* asset;
  uint64_t values = 0;

  void Text(const std::string& name, const std::string& got, const std::string& wanted) {
    ++values;
    if (got != wanted) failures.Fail("%s: %s is \"%s\", the file's \"%s\"", asset, name.c_str(), got.c_str(), wanted.c_str());
  }
  void Int(const std::string& name, int64_t got, int64_t wanted) {
    ++values;
    if (got != wanted) failures.Fail("%s: %s is %lld, the file's %lld", asset, name.c_str(), static_cast<long long>(got), static_cast<long long>(wanted));
  }
  void Bytes(const std::string& name, const std::optional<std::vector<uint8_t>>& got, const std::vector<uint8_t>& wanted) {
    ++values;
    if (!got || *got != wanted) failures.Fail("%s: %s differs from the package's (%zu bytes installed, %zu in the package)", asset, name.c_str(), got ? got->size() : size_t(0), wanted.size());
  }
};

std::string FileText(const std::vector<uint8_t>& bytes) { return std::string(bytes.begin(), bytes.end()); }

// ---- Meta font lists: the console's reading (MetaFontCollection::Init, 82AD2360) ----

// A "key=GAME:\path{scale}" line: the file (from the game folder, with forward slashes) and the scale (1 without one).
void FileLine(std::string_view line, std::string* file, float* scale) {
  const size_t equals = line.find('=');
  std::string_view path = equals == std::string_view::npos ? std::string_view() : line.substr(equals + 1);
  *scale = 1.0f;
  if (const size_t brace = path.find('{'); brace != std::string_view::npos) {
    *scale = std::stof(std::string(path.substr(brace + 1)));
    path = path.substr(0, brace);
  }
  if (path.starts_with("GAME:\\")) path.remove_prefix(6);
  file->assign(path);
  for (char& c : *file) c = c == '\\' ? '/' : c;
}

// The strike bitmap file a fontcachesbm asset was traced from: the installed one is a font (.ttf), which does not name it, so
// it is read where the installer finds it, the eurobitmap line of its language's own meta font list. Empty without one.
std::string StrikeFile(const fs::path& game, const std::string& asset) {
  constexpr std::string_view kPrefix = "aid_fontcachesbm_pinata_";
  if (!asset.starts_with(kPrefix)) return {};
  const std::optional<std::vector<uint8_t>> list = tests::ReadFile(game / "Beta/vincedata" / ("metafont_" + asset.substr(kPrefix.size()) + ".ini"));
  if (!list) return {};
  const std::string text = FileText(*list);
  const size_t line = text.find("eurobitmap=");
  if (line == std::string::npos) return {};
  std::string file;
  float scale = 1.0f;
  FileLine(std::string_view(text).substr(line, text.find_first_of("\r\n", line) - line), &file, &scale);
  return file;
}

void CompareMetaFontList(Compare& compare, const std::vector<uint8_t>& file, const fc::fontcacheMetaFontList_s& list, const std::map<std::string, std::string>& sources) {
  std::vector<std::string> lines;
  std::string line;
  for (const char c : FileText(file)) {
    if (c == '\n') {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      lines.push_back(line);
      line.clear();
    } else {
      line += c;
    }
  }
  lines.push_back(line);
  size_t font = 0;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i].empty() || lines[i][0] == ';') continue;
    if (font >= list.fonts.size()) {
      compare.failures.Fail("%s: the record has %zu fonts, the file more", compare.asset, list.fonts.size());
      return;
    }
    const fc::fontcacheMetaFont_s& record = list.fonts[font];
    compare.Int("id", record.id, std::stol(lines[i].substr(1)));
    const fc::fontcacheMetaFontFace_s* faces[] = {&record.euro, &record.ea};
    for (size_t f = 0; f < 2 && i + 2 * f + 2 < lines.size(); ++f) {
      std::string abc, bitmap;
      float scale = 1.0f, unused = 1.0f;
      FileLine(lines[i + 1 + 2 * f], &abc, &scale);
      FileLine(lines[i + 2 + 2 * f], &bitmap, &unused);
      const auto source = [&](const std::string& asset) { const auto found = sources.find(asset); return found != sources.end() ? found->second : "(not a font cache asset) " + asset; };
      compare.Text(std::format("font {} face {} abc", font, f), source(faces[f]->abc), abc);
      compare.Int(std::format("font {} face {} abc scale bits", font, f), std::bit_cast<uint32_t>(faces[f]->abcScale), std::bit_cast<uint32_t>(scale));
      compare.Text(std::format("font {} face {} bitmap", font, f), source(faces[f]->bitmap), bitmap);
    }
    if (i + 5 < lines.size()) compare.Int("offset", record.offset, std::stol(lines[i + 5].substr(lines[i + 5].find('=') + 1)));
    ++font;
    i += 5;
  }
  compare.Int("fonts", static_cast<int64_t>(list.fonts.size()), static_cast<int64_t>(font));
}

// ---- Pre cache lists: UTF-16 big endian after the byte order mark ----

void ComparePreCache(Compare& compare, const std::vector<uint8_t>& file, const fc::fontcachePreCacheList_s& list) {
  const size_t characters = file.size() >= 2 ? (file.size() - 2) / 2 : 0;
  compare.Int("characters", static_cast<int64_t>(list.characters.size()), static_cast<int64_t>(characters));
  for (size_t i = 0; i < characters && i < list.characters.size(); ++i) compare.Int(std::format("character {}", i), list.characters[i], install::LoadBigU16(file.data() + 2 + 2 * i));
}

// ---- The theme: an STFS package ----

std::string Utf16Field(const std::vector<uint8_t>& file, size_t at, size_t bytes) {
  std::u16string text;
  for (size_t i = 0; i + 1 < bytes && install::LoadBigU16(file.data() + at + i) != 0; i += 2) text += char16_t(install::LoadBigU16(file.data() + at + i));
  std::string utf8;
  for (const char16_t c : text) {
    if (c < 0x80) {
      utf8 += char(c);
    } else if (c < 0x800) {
      utf8 += char(0xC0 | (c >> 6));
      utf8 += char(0x80 | (c & 0x3F));
    } else {
      utf8 += char(0xE0 | (c >> 12));
      utf8 += char(0x80 | ((c >> 6) & 0x3F));
      utf8 += char(0x80 | (c & 0x3F));
    }
  }
  return utf8;
}

void CompareTheme(Compare& compare, const std::vector<uint8_t>& file, const entitySceneControlPinataChallengesTheme_s& theme, const fs::path& folder) {
  compare.Int("contentType", theme.contentType, install::LoadBigU32(file.data() + 0x344));
  compare.Int("titleId", theme.titleId, install::LoadBigU32(file.data() + 0x360));
  compare.Text("titleName", theme.titleName, Utf16Field(file, 0x1691, 0x80));
  compare.Int("displayNames", static_cast<int64_t>(theme.displayNames.size()), 12);
  compare.Int("descriptions", static_cast<int64_t>(theme.descriptions.size()), 12);
  for (size_t i = 0; i < 12 && i < theme.displayNames.size() && i < theme.descriptions.size(); ++i) {
    const size_t names = i < 9 ? 0x411 + i * 0x100 : 0x541A + (i - 9) * 0x100;
    const size_t descriptions = i < 9 ? 0xD11 + i * 0x100 : 0x941A + (i - 9) * 0x100;
    compare.Text(std::format("displayNames[{}]", i), theme.displayNames[i], Utf16Field(file, names, 0x100));
    compare.Text(std::format("descriptions[{}]", i), theme.descriptions[i], Utf16Field(file, descriptions, 0x100));
  }
  const auto installed = [&](const std::string& image) { return tests::ReadFile(folder / fs::path(std::u8string(image.begin(), image.end()))); };
  const auto span = [&](size_t at, size_t bytes) { return std::vector<uint8_t>(file.begin() + at, file.begin() + at + bytes); };
  compare.Bytes("thumbnail", installed(theme.thumbnail), span(0x171A, install::LoadBigU32(file.data() + 0x1712)));
  compare.Bytes("titleThumbnail", installed(theme.titleThumbnail), span(0x571A, install::LoadBigU32(file.data() + 0x1716)));

  // The file table: its first block and count in the volume descriptor (little endian), data blocks from a block past
  // the first hash table, a hash table every 170 blocks.
  const uint32_t tableBlock = file[0x37E] | (file[0x37F] << 8) | (file[0x380] << 16);
  const size_t dataStart = ((install::LoadBigU32(file.data() + 0x340) + 0xFFF) & ~size_t(0xFFF)) + 0x1000;
  const auto blockAt = [&](uint32_t block) { return dataStart + size_t(block + (block >= 0xAA ? block / 0xAA + 1 : 0)) * 0x1000; };
  size_t wallpapers = 0;
  for (size_t at = blockAt(tableBlock); file[at] != 0; at += 0x40) {
    const std::string name(reinterpret_cast<const char*>(file.data() + at), file[at + 0x28] & 0x3F);
    const uint32_t start = file[at + 0x2F] | (file[at + 0x30] << 8) | (file[at + 0x31] << 16);
    const uint32_t size = install::LoadBigU32(file.data() + at + 0x34);
    std::vector<uint8_t> data;
    for (uint32_t block = start; data.size() < size; ++block) {
      const size_t take = std::min<size_t>(0x1000, size - data.size());
      data.insert(data.end(), file.begin() + blockAt(block), file.begin() + blockAt(block) + take);
    }
    if (name == "DashStyle") {
      compare.Int("dashStyle", theme.dashStyle, install::LoadBigU32(data.data()));
    } else if (name == "GuideTile.png") {
      compare.Bytes(name, installed(theme.guideTile), data);
    } else if (wallpapers < theme.wallpapers.size()) {
      compare.Bytes(name, installed(theme.wallpapers[wallpapers++]), data);
    } else {
      compare.failures.Fail("%s: the package's %s is not in the record", compare.asset, name.c_str());
    }
  }
  compare.Int("wallpapers", static_cast<int64_t>(theme.wallpapers.size()), static_cast<int64_t>(wallpapers));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: vincedata_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  native::assets::Index index;
  std::string why;
  if (!fs::is_directory(game / "Beta/vincedata") || !index.Load(content, &why) || index.CountOfType("vincedata") == 0) {
    std::printf("vincedata_check: skipped (no Beta/vincedata under %s or no vincedata assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  // The file each font cache asset was installed from.
  std::map<std::string, std::string> sources;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.file.empty()) continue;
    if (row.type == "fontcacheabc") {
      const std::optional<std::vector<uint8_t>> json = tests::ReadFile(content / fs::path(std::u8string(row.file.begin(), row.file.end())));
      const nlohmann::json document = json ? nlohmann::json::parse(json->begin(), json->end(), nullptr, false) : nlohmann::json();
      if (document.is_object() && document.contains("file")) sources[row.name] = document["file"].get<std::string>();
    } else if (row.type == "fontcachesbm") {
      if (const std::string bitmap = StrikeFile(game, row.name); !bitmap.empty()) sources[row.name] = bitmap;
    }
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  std::map<std::string, uint32_t> kinds;
  uint64_t values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "vincedata") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    const std::string_view name = row.name;
    const std::string source = name.starts_with("aid_vincedata_pinata_fontcache_localisedini_") ? std::format("Beta/vincedata/metafont_{}.ini", name.substr(44)) : name.starts_with("aid_vincedata_pinata_precache_") ? std::format("Beta/vincedata/precache_{}.ini", name.substr(30)) : std::string("Beta/vincedata/completedrecords.theme");
    const std::optional<std::vector<uint8_t>> file = tests::ReadFile(game / source);
    if (row.file.empty() || !file) {
      failures.Fail("%s: not installed, or %s not read", asset, source.c_str());
      continue;
    }
    const fs::path installed = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderVincedata.load(native::assets::LoadRequest{row, installed, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    Compare compare{failures, asset};
    if (source.ends_with(".theme")) {
      CompareTheme(compare, *file, *static_cast<const entitySceneControlPinataChallengesTheme_s*>(loaded.data), installed.parent_path());
      ++kinds["theme"];
    } else if (source.find("/precache_") != std::string::npos) {
      ComparePreCache(compare, *file, *static_cast<const fc::fontcachePreCacheList_s*>(loaded.data));
      ++kinds["preCache"];
    } else {
      CompareMetaFontList(compare, *file, *static_cast<const fc::fontcacheMetaFontList_s*>(loaded.data), sources);
      ++kinds["metaFontList"];
    }
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("vincedata_check: %u of %u vincedata assets the same as the game's files (%u meta font lists, %u pre cache lists, %u themes; %llu values compared)\n", same, assets, kinds["metaFontList"], kinds["preCache"], kinds["theme"], static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("vincedata_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
