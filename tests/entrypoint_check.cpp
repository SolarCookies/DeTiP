// entrypoint_check: the installed entry point assets, as the entry point loader gives them to the game (the native
// record garden::gardenEntryPointAsset_s, game/garden/garden_entrypoint_types.h), against what stage 1 reads from the
// game's own pack (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/entrypoint.cpp, the loader assets/loaders/entrypoint.cpp).
//
// Stage 1's readers step an entry point asset's dbID records in place (dbIdGetNextOfType, 821FAF80): each record's type
// word (+0), the next record at the type's size on (g_dbIdRecordSizes, 0x82116600: 4, 8, 20, 12, 8), until a record of
// type 0. By type they read: a RegionId's regionId (+4, a halfword); a PinataEntry's markerId (+4, a halfword),
// firstFlag (+8), secondFlag (+12) and stat (+16); a PinataPeekWalkthrough's peekMarkerId (+4), walkFromId (+6) and
// walkToId (+8), halfwords; a PinataReturn's markerId (+4, a halfword). Every reader asks for one type at a time, in the
// chain's order. So for every entry point asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, steps it as stage 1 does,
// loads content/entrypoint/<name>.json through the loader, and compares each record with the next one of its type in
// the record's groups, member by member, and that every group holds exactly the pack's records of its type.
//
// Usage: entrypoint_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no entry point assets.

#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/garden/garden_entrypoint_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderEntrypoint;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace garden = detip::native::garden;

constexpr int kSkipped = 77;

// The retail record sizes by type (g_dbIdRecordSizes) and the types.
constexpr uint32_t kRecordSizes[] = {4, 8, 20, 12, 8};
constexpr uint32_t kRegionId = 1;
constexpr uint32_t kPinataEntry = 2;
constexpr uint32_t kPinataPeekWalkthrough = 3;
constexpr uint32_t kPinataReturn = 4;

// One entry point asset compared: the pack's block beside the loader's record.
class Compare {
 public:
  Compare(const char* asset, const std::vector<uint8_t>& block, tests::Failures& failures) : asset_(asset), block_(block), failures_(failures) {}

  uint64_t values = 0;

  void Half(size_t at, const char* name, uint32_t got) {
    ++values;
    const uint32_t want = (static_cast<uint32_t>(block_[at]) << 8) | block_[at + 1];
    if (want != got) failures_.Fail("%s: the record at +%zu: %s is %u, the pack's %u", asset_, at, name, got, want);
  }

  void Word(size_t at, const char* name, int32_t got) {
    ++values;
    const int32_t want = static_cast<int32_t>(install::LoadBigU32(block_.data() + at));
    if (want != got) failures_.Fail("%s: the record at +%zu: %s is %d, the pack's %d", asset_, at, name, got, want);
  }

 private:
  const char* asset_;
  const std::vector<uint8_t>& block_;
  tests::Failures& failures_;
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: entrypoint_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("entrypoint") == 0) {
    std::printf("entrypoint_check: skipped (no pack under %s or no entry point assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t values = 0;
  uint64_t byType[std::size(kRecordSizes)] = {};
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "entrypoint") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (row.file.empty() || !block) {
      failures.Fail("%s: not installed or not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderEntrypoint.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto& record = *static_cast<const garden::gardenEntryPointAsset_s*>(loaded.data);
    Compare compare(asset, *block, failures);

    // Stage 1's walk: each record's type's size on, to the record of type 0.
    size_t regions = 0, entries = 0, peeks = 0, returns = 0;
    size_t at = 0;
    for (;;) {
      if (at + 4 > block->size()) {
        failures.Fail("%s: the pack's record at +%zu runs past its %zu bytes", asset, at, block->size());
        break;
      }
      const uint32_t type = install::LoadBigU32(block->data() + at);
      if (type == 0) break;
      if (type >= std::size(kRecordSizes) || at + kRecordSizes[type] > block->size()) {
        failures.Fail("%s: the pack's record at +%zu is of type %u", asset, at, type);
        break;
      }
      ++byType[type];
      if (type == kRegionId) {
        if (regions < record.regions.size()) compare.Half(at + 4, "regionId", record.regions[regions]);
        ++regions;
      } else if (type == kPinataEntry) {
        if (entries < record.entries.size()) {
          const garden::gardenEntryPointEntry_s& entry = record.entries[entries];
          compare.Half(at + 4, "markerId", entry.markerId);
          compare.Word(at + 8, "firstFlag", entry.firstFlag);
          compare.Word(at + 12, "secondFlag", entry.secondFlag);
          compare.Word(at + 16, "stat", entry.stat);
        }
        ++entries;
      } else if (type == kPinataPeekWalkthrough) {
        if (peeks < record.peekWalkthroughs.size()) {
          const garden::gardenEntryPointPeekWalkthrough_s& markers = record.peekWalkthroughs[peeks];
          compare.Half(at + 4, "peekMarkerId", markers.peekMarkerId);
          compare.Half(at + 6, "walkFromId", markers.walkFromId);
          compare.Half(at + 8, "walkToId", markers.walkToId);
        }
        ++peeks;
      } else if (type == kPinataReturn) {
        if (returns < record.returns.size()) compare.Half(at + 4, "markerId", record.returns[returns]);
        ++returns;
      }
      at += kRecordSizes[type];
    }
    if (regions != record.regions.size()) failures.Fail("%s: %zu regions, the pack's %zu", asset, record.regions.size(), regions);
    if (entries != record.entries.size()) failures.Fail("%s: %zu entries, the pack's %zu", asset, record.entries.size(), entries);
    if (peeks != record.peekWalkthroughs.size()) failures.Fail("%s: %zu peek and walkthrough records, the pack's %zu", asset, record.peekWalkthroughs.size(), peeks);
    if (returns != record.returns.size()) failures.Fail("%s: %zu returns, the pack's %zu", asset, record.returns.size(), returns);
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  const auto n = [](uint64_t value) { return static_cast<unsigned long long>(value); };
  std::printf("entrypoint_check: %u of %u entry point assets the same as the pack (records: region %llu, entry %llu, peek and walkthrough %llu, return %llu; %llu values compared)\n", same, assets, n(byType[kRegionId]), n(byType[kPinataEntry]), n(byType[kPinataPeekWalkthrough]), n(byType[kPinataReturn]), n(values));
  if (failures.Count() != 0) {
    std::printf("entrypoint_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
