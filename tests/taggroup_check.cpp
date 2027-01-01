// taggroup_check: the installed tag group assets, as the taggroup loader gives them to the game (the native record
// support::supportPinataTagGroupAsset_s, game/support/support_pinata_taggroup_types.h), against what stage 1 reads from
// the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/
// taggroup.cpp, the loader assets/loaders/taggroup.cpp).
//
// Stage 1's meReadAsset steps an asset's items in place by the item size table (16 bytes, 24 for an Asset item, 8 for
// TagNull and LinkIndex) until the TagNull item (typeId 2), and reads each by its typeId: a TagId's or TagClass's tag
// or class (+4) and mask (+8), an Asset's included group (+8, an aid) and mask (+16), a LinkIndex's index (+4), and
// hands the runtime items to the populate functions, which read their tag or class (+4) and mask (+8). So for every
// taggroup asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through
// debug_hash.bin) with the installer's caff reader, steps it as stage 1 does, loads content/taggroup/<name>.json
// through the loader, and compares item by item: the typeId and every member where stage 1 reads it (the runtime tag
// and class items, which no reader reads, at their +4 and +8 all the same).
//
// Usage: taggroup_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no taggroup assets.

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/support/support_pinata_taggroup_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderTaggroup;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace support = detip::native::support;
using TypeId = support::supportPinataTagGroupTypeId_e;

constexpr int kSkipped = 77;
constexpr size_t kMaxItems = 65536;
constexpr uint32_t kItemSizes[] = {16, 24, 8, 16, 16, 16, 16, 16, 16, 8, 16, 16};  // stage 1's item size table
constexpr uint32_t kTagNull = 2;

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: taggroup_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("taggroup") == 0) {
    std::printf("taggroup_check: skipped (no pack under %s or no taggroup assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t items = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "taggroup") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block) {
      failures.Fail("%s: not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderTaggroup.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const support::supportPinataTagGroupAsset_s*>(loaded.data);
    const int before = failures.Count();
    const auto word = [&](size_t at) { return install::LoadBigU32(block->data() + at); };
    const auto compare = [&](size_t place, const char* name, size_t at, uint32_t got) {
      ++values;
      if (got != word(at)) failures.Fail("%s: item %zu %s is %u, the pack's %u", asset, place, name, got, word(at));
    };
    // Stage 1's walk: by the item size table until the TagNull item.
    size_t at = 0, place = 0;
    while (at + 4 <= block->size() && word(at) != kTagNull && place < kMaxItems) {
      const uint32_t type = word(at);
      if (type >= sizeof(kItemSizes) / sizeof(kItemSizes[0]) || at + kItemSizes[type] > block->size()) {
        failures.Fail("%s: item %zu (typeId %u) is not one stage 1 can step past", asset, place, type);
        break;
      }
      if (place >= record.items.size()) {
        failures.Fail("%s: the pack has an item %zu (typeId %u) the record lacks", asset, place, type);
        break;
      }
      const support::supportPinataTagGroupItem_s& item = record.items[place];
      compare(place, "typeId", at, static_cast<uint32_t>(item.typeId));
      if (static_cast<uint32_t>(item.typeId) == type) {
        switch (item.typeId) {
          case TypeId::supportPinataTagGroup_Asset:
            ++values;
            if (tests::AidOf(item.taggroup) != tests::Pack::BigU64(block->data() + at + 8)) failures.Fail("%s: item %zu taggroup is %016llx, the pack's %016llx", asset, place, static_cast<unsigned long long>(tests::AidOf(item.taggroup)), static_cast<unsigned long long>(tests::Pack::BigU64(block->data() + at + 8)));
            compare(place, "mask", at + 16, item.mask);
            break;
          case TypeId::supportPinataTagGroup_LinkIndex:
            compare(place, "index", at + 4, item.index);
            break;
          default:
            // tagDb, classDb, tag and tagClass share the word.
            compare(place, "tagDb", at + 4, static_cast<uint32_t>(item.tagDb));
            compare(place, "mask", at + 8, item.mask);
            break;
        }
      }
      at += kItemSizes[type];
      ++place;
    }
    if (place != record.items.size()) failures.Fail("%s: the record has %zu items, the pack %zu before its TagNull item", asset, record.items.size(), place);
    items += place;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("taggroup_check: %u of %u taggroup assets the same as the pack, %llu items, %llu values compared\n", same, assets, static_cast<unsigned long long>(items), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("taggroup_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
