// xuicachefile_check: the installed XUI package dependency lists, as the xuicachefile loader gives them to the game
// (the native record ui::uiXuiCacheFileList_s, game/ui/ui_xui/ui_xui_managers_types.h), against what stage 1 reads from
// the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/xuicachefile.cpp, the loader assets/loaders/xuicachefile.cpp).
//
// Stage 1's meCacheFiles reads a list in place: its .data, big endian, a chain of 16 byte entries (the type at +0, the
// bytes to the next at +4, the file's aid at +8) it walks until an entry of type 0. So for every xuicachefile asset of
// the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin)
// with the installer's caff reader, walks the chain as meCacheFiles does, loads content/xuicachefile/<name>.json
// through the loader, and compares file by file:
//
// * the same number of files as the chain's entries;
// * each file's type and aid the entry's, and its name the index's name of that aid (16 hex digits for an aid no asset
//   of the index has);
//
// and prints which assets the lists name: the counts by entry type and by asset type, of those the install has a file
// for, and the entries naming an aid no asset of the index has (the game's data holds one, a text in the journal's
// list that no asset of this build is; the pack's own data, which the loader keeps, not failed).
//
// Usage: xuicachefile_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1
// when anything differs, 77 (skipped, for ctest) when the game folder or the install has no xuicachefile assets.

#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderXuicachefile;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;

constexpr int kSkipped = 77;
constexpr size_t kEntryBytes = 16;     // type, bytes to the next, aid
constexpr size_t kEntryNext = 4;
constexpr size_t kEntryAid = 8;
constexpr size_t kMaxEntries = 4096;   // a chain longer than this is broken

// One entry of the pack's chain: its type and its file's aid.
struct Entry {
  int32_t type = 0;
  uint64_t aid = 0;
};

// The pack's chain as meCacheFiles walks it: each entry's size taken to the next until a type 0. None when it runs past
// the asset.
std::optional<std::vector<Entry>> PackChain(const std::vector<uint8_t>& block) {
  std::vector<Entry> entries;
  for (size_t at = 0; entries.size() < kMaxEntries;) {
    if (block.size() - at < 8) return std::nullopt;
    const int32_t type = int32_t(install::LoadBigU32(block.data() + at));
    if (type == 0) return entries;
    if (block.size() - at < kEntryBytes) return std::nullopt;
    entries.push_back({type, tests::AidOf(block.data() + at + kEntryAid)});
    at += install::LoadBigU32(block.data() + at + kEntryNext);
  }
  return std::nullopt;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: xuicachefile_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("xuicachefile") == 0) {
    std::printf("xuicachefile_check: skipped (no pack under %s or no xuicachefile assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t lists = 0, same = 0, files = 0;
  // The files the lists name, by entry type and by asset type, and how many of them the install has a file for.
  std::map<int32_t, uint32_t> named, installed;
  std::map<std::string, uint32_t> namedTypes;
  std::vector<std::string> dangling;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "xuicachefile") continue;
    ++lists;
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    const std::optional<std::vector<Entry>> chain = block ? PackChain(*block) : std::nullopt;
    if (!chain) {
      failures.Fail("%s: not read from the pack, or its chain runs past the asset", row.name.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderXuicachefile.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto& list = *static_cast<const native::ui::uiXuiCacheFileList_s*>(loaded.data);

    const int before = failures.Count();
    if (list.files.size() != chain->size()) {
      failures.Fail("%s: the loader gives %zu files, the pack's chain %zu", row.name.c_str(), list.files.size(), chain->size());
    }
    for (size_t e = 0; e < chain->size() && e < list.files.size(); ++e) {
      const Entry& expected = (*chain)[e];
      const native::ui::uiXuiCacheFile_s& entry = list.files[e];
      const int32_t found = index.FindAid(expected.aid);
      const std::string name = found >= 0 ? index.Row(static_cast<uint32_t>(found)).name : native::assets::AidText(expected.aid);
      if (entry.type != expected.type) {
        failures.Fail("%s: file %zu is of type %d, the pack's entry %d", row.name.c_str(), e, entry.type, expected.type);
      }
      if (tests::AidOf(entry.aid) != expected.aid) {
        failures.Fail("%s: file %zu is %016llx, the pack's %016llx", row.name.c_str(), e, static_cast<unsigned long long>(tests::AidOf(entry.aid)), static_cast<unsigned long long>(expected.aid));
      }
      if (entry.name != name) {
        failures.Fail("%s: file %zu is named \"%s\", the pack's aid is \"%s\"", row.name.c_str(), e, entry.name.c_str(), name.c_str());
      }
      ++files;
      ++named[expected.type];
      if (found < 0) {
        char text[64];
        std::snprintf(text, sizeof(text), "entry %zu, aid %016llx", e, static_cast<unsigned long long>(expected.aid));
        dangling.push_back(row.name + " " + text);
        continue;
      }
      const native::assets::IndexRow& target = index.Row(static_cast<uint32_t>(found));
      ++namedTypes[target.type];
      if (!target.file.empty()) ++installed[expected.type];
    }
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("xuicachefile: %u lists, %u the same as the pack file by file, %u files compared\n", lists, same, files);
  for (const auto& [type, count] : named) std::printf("  entries of type %d: %u, %u of them installed\n", type, count, installed[type]);
  for (const auto& [type, count] : namedTypes) std::printf("  files of asset type %s: %u\n", type.c_str(), count);
  std::printf("  entries naming an aid no asset of the index has (the game's own data): %zu\n", dangling.size());
  for (const std::string& entry : dangling) std::printf("    %s\n", entry.c_str());
  if (failures.Count() > 0) {
    std::printf("xuicachefile_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("xuicachefile_check: all match\n");
  return 0;
}
