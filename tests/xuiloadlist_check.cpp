// xuiloadlist_check: the installed XUI load lists, as the xuiloadlist loader gives them to the game (the native record
// ui::uiXuiLoadList_s, game/ui/ui_xui/ui_xui_managers_types.h), against the game's own pack (docs/native_install.md 10,
// Adding an asset type; the converter is install/converters/xuiloadlist.cpp, the loader
// assets/loaders/xuiloadlist.cpp).
//
// No stage 1 code reads a load list, so this walks the pack's chain as the beta PDB lays it out: each entry's type
// (uiXuiLoadListEntry_e) at +0 and its size at +4 taken to the next, its 256 byte name at +8, until the Null entry. For
// every xuiloadlist asset of the install's index.csv it reads the asset's caff from Beta/packed/debug_pack.bin (found
// through debug_hash.bin) with the installer's caff reader, loads content/xuiloadlist/<name>.json through the loader,
// and compares entry by entry: the count, each type and each name.
//
// Usage: xuiloadlist_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no xuiloadlist assets.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderXuiloadlist;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;

constexpr int kSkipped = 77;
constexpr size_t kHeadBytes = 8;
constexpr size_t kNameBytes = 256;
constexpr size_t kMaxEntries = 1024;

struct Entry {
  int32_t type = 0;
  std::string name;
};

// The pack's chain: each entry's size taken to the next until a Null entry. None when it runs past the asset.
std::optional<std::vector<Entry>> PackChain(const std::vector<uint8_t>& block) {
  std::vector<Entry> entries;
  for (size_t at = 0; entries.size() < kMaxEntries;) {
    if (block.size() < at || block.size() - at < kHeadBytes) return std::nullopt;
    const int32_t type = int32_t(install::LoadBigU32(block.data() + at));
    if (type == 0) return entries;
    if (block.size() - at < kHeadBytes + kNameBytes) return std::nullopt;
    const char* name = reinterpret_cast<const char*>(block.data() + at + kHeadBytes);
    entries.push_back({type, std::string(name, strnlen(name, kNameBytes))});
    at += install::LoadBigU32(block.data() + at + 4);
  }
  return std::nullopt;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: xuiloadlist_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("xuiloadlist") == 0) {
    std::printf("xuiloadlist_check: skipped (no pack under %s or no xuiloadlist assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t lists = 0, same = 0, entries = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "xuiloadlist") continue;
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
    if (!native::assets::kLoaderXuiloadlist.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto& list = *static_cast<const native::ui::uiXuiLoadList_s*>(loaded.data);
    const int before = failures.Count();
    if (list.entries.size() != chain->size()) failures.Fail("%s: the loader gives %zu entries, the pack's chain %zu", row.name.c_str(), list.entries.size(), chain->size());
    for (size_t e = 0; e < chain->size() && e < list.entries.size(); ++e) {
      ++entries;
      if (static_cast<int32_t>(list.entries[e].type) != (*chain)[e].type) failures.Fail("%s: entry %zu is of type %d, the pack's %d", row.name.c_str(), e, static_cast<int32_t>(list.entries[e].type), (*chain)[e].type);
      if (list.entries[e].name != (*chain)[e].name) failures.Fail("%s: entry %zu names \"%s\", the pack's \"%s\"", row.name.c_str(), e, list.entries[e].name.c_str(), (*chain)[e].name.c_str());
    }
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("xuiloadlist: %u lists, %u the same as the pack entry by entry, %u entries compared\n", lists, same, entries);
  if (failures.Count() > 0) {
    std::printf("xuiloadlist_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("xuiloadlist_check: all match\n");
  return 0;
}
