// aidlist_check: the installed lists of assets, as the aidlist loader gives them to the game (the native record
// asset::assetList_s, game/asset/asset_list_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/aidlist.cpp, the loader
// assets/loaders/aidlist.cpp).
//
// Stage 1 reads a list in place: its .data, a run of 8 byte aids it walks until a zero aid. So for every aidlist asset
// of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through
// debug_hash.bin) with the installer's caff reader, takes the list as stage 1's readers see it (the aids up to the
// first zero one, or to the block's end for the one list with none), loads content/aidlist/<name>.csv through the
// loader, and compares item by item:
//
// * the same number of items;
// * each item's aid the pack's, and its name the index's name of that aid (16 hex digits for an aid no asset of the
//   index has);
//
// and prints which assets the lists name: the counts by asset type, of those the install has a file for, the lists
// with no zero aid of their own, and the items naming an aid no asset of the index has (the pack's own data, which the
// loader keeps; not failed).
//
// Usage: aidlist_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no aidlist assets.

#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/asset/asset_list_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderAidlist;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;

constexpr int kSkipped = 77;
constexpr size_t kAidBytes = 8;

// The list as stage 1's readers walk it: the aids up to the first zero one, or to the block's end. Whether it had a
// zero aid of its own goes to *ended.
std::vector<uint64_t> PackList(const std::vector<uint8_t>& block, bool* ended) {
  std::vector<uint64_t> aids;
  *ended = false;
  for (size_t at = 0; at + kAidBytes <= block.size(); at += kAidBytes) {
    const uint64_t aid = tests::AidOf(block.data() + at);
    if (aid == 0) {
      *ended = true;
      break;
    }
    aids.push_back(aid);
  }
  return aids;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: aidlist_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("aidlist") == 0) {
    std::printf("aidlist_check: skipped (no pack under %s or no aidlist assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t lists = 0, same = 0, items = 0;
  // The assets the lists name, by type, and how many of them the install has a file for.
  std::map<std::string, uint32_t> named, installed;
  std::vector<std::string> dangling, unended;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "aidlist") continue;
    ++lists;
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block) {
      failures.Fail("%s: not read from the pack", row.name.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderAidlist.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto& list = *static_cast<const native::asset::assetList_s*>(loaded.data);

    bool ended = false;
    const std::vector<uint64_t> expected = PackList(*block, &ended);
    if (!ended) unended.push_back(row.name);
    const int before = failures.Count();
    if (list.items.size() != expected.size()) {
      failures.Fail("%s: the loader gives %zu items, the pack %zu", row.name.c_str(), list.items.size(), expected.size());
    }
    for (size_t e = 0; e < expected.size() && e < list.items.size(); ++e) {
      const native::asset::assetListItem_s& item = list.items[e];
      const uint64_t aid = expected[e];
      const int32_t found = index.FindAid(aid);
      const std::string name = found >= 0 ? index.Row(static_cast<uint32_t>(found)).name : native::assets::AidText(aid);
      if (tests::AidOf(item.aid) != aid) {
        failures.Fail("%s: item %zu is %016llx, the pack's %016llx", row.name.c_str(), e, static_cast<unsigned long long>(tests::AidOf(item.aid)), static_cast<unsigned long long>(aid));
      }
      if (item.name != name) {
        failures.Fail("%s: item %zu is named \"%s\", the pack's aid is \"%s\"", row.name.c_str(), e, item.name.c_str(), name.c_str());
      }
      ++items;
      if (found < 0) {
        char text[64];
        std::snprintf(text, sizeof(text), "item %zu, aid %016llx", e, static_cast<unsigned long long>(aid));
        dangling.push_back(row.name + " " + text);
        continue;
      }
      const native::assets::IndexRow& target = index.Row(static_cast<uint32_t>(found));
      ++named[target.type];
      if (!target.file.empty()) ++installed[target.type];
    }
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("aidlist: %u lists, %u the same as the pack item by item, %u items compared\n", lists, same, items);
  for (const auto& [type, count] : named) std::printf("  items of asset type %s: %u, %u of them installed\n", type.c_str(), count, installed[type]);
  std::printf("  lists with no zero aid of their own at their end: %zu\n", unended.size());
  for (const std::string& name : unended) std::printf("    %s\n", name.c_str());
  std::printf("  items naming an aid no asset of the index has (the game's own data): %zu\n", dangling.size());
  for (const std::string& entry : dangling) std::printf("    %s\n", entry.c_str());
  if (failures.Count() > 0) {
    std::printf("aidlist_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("aidlist_check: all match\n");
  return 0;
}
