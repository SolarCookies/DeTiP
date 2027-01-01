// statetable_check: the installed state tables, as the statetable loader gives them to the game (the native record of
// actor::actorBodyStateTableEntry_s, game/actor/actor_body_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/statetable.cpp, the
// loader assets/loaders/statetable.cpp).
//
// Stage 1's body takes a state table asset's entries in place, as many as its size holds 384 byte entries
// (_actorBodyInstConstruct), and its readers read each entry's stateId (+0, 64 bytes), stateParamsName (+64, 128),
// moveParamsName (+192, 128) and animLabel (+320, 64) as text. So for every statetable asset of the install's index.csv
// this reads the asset's caff from Beta/packed/debug_pack.bin with the installer's caff reader, and compares the
// record's entry count (up to its end entry, as the native body counts it) and every entry's four texts.
//
// Usage: statetable_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no statetable assets.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/actor/actor_body_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderStatetable;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
using native::actor::actorBodyStateTableEntry_s;

constexpr int kSkipped = 77;
constexpr size_t kEntryBytes = 384;

// The text of a char array of the pack's entry, up to its zero.
std::string PackText(const std::vector<uint8_t>& block, size_t at, size_t bytes) {
  const char* start = reinterpret_cast<const char*>(block.data() + at);
  return std::string(start, strnlen(start, bytes));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: statetable_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("statetable") == 0) {
    std::printf("statetable_check: skipped (no pack under %s or no statetable assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t entries = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "statetable") continue;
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
    if (!native::assets::kLoaderStatetable.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto* record = static_cast<const actorBodyStateTableEntry_s*>(loaded.data);
    const uint32_t count = native::actor::actorBodyStateTableCountEntries(record);
    const size_t wanted = block->size() / kEntryBytes;
    ++values;
    if (count != wanted) failures.Fail("%s: %u entries, the pack's %zu", asset, count, wanted);
    for (size_t i = 0; i < count && i < wanted; ++i) {
      const size_t at = i * kEntryBytes;
      const struct {
        const char* name;
        const char* got;
        size_t offset;
        size_t bytes;
      } members[] = {{"stateId", record[i].stateId, 0, 64}, {"stateParamsName", record[i].stateParamsName, 64, 128}, {"moveParamsName", record[i].moveParamsName, 192, 128}, {"animLabel", record[i].animLabel, 320, 64}};
      for (const auto& member : members) {
        ++values;
        const std::string want = PackText(*block, at + member.offset, member.bytes);
        if (want != member.got) failures.Fail("%s: entry %zu %s is \"%s\", the pack's \"%s\"", asset, i, member.name, member.got, want.c_str());
      }
    }
    entries += count;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("statetable_check: %u of %u state tables the same as the pack (%llu entries, %llu values compared)\n", same, assets, static_cast<unsigned long long>(entries), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("statetable_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
