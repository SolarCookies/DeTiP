// scripttable_check: the installed script tables, as the scripttable loader gives them to the game (the native record of
// actor::actorMindScriptTableEntry_s, game/actor/actor_mind_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/scripttable.cpp, the
// loader assets/loaders/scripttable.cpp).
//
// Stage 1's mind takes a script table asset's entries in place, as many as its size holds 192 byte entries
// (_actorMindInstConstruct), and its readers read each entry's name (+0, 64 bytes) and scriptAid (+64, 128) as text. So
// for every scripttable asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin with
// the installer's caff reader, and compares the record's entry count (up to its end entry, as the native mind counts it)
// and every entry's two texts.
//
// Usage: scripttable_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no scripttable assets.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/actor/actor_mind_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderScripttable;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
using native::actor::actorMindScriptTableEntry_s;

constexpr int kSkipped = 77;
constexpr size_t kEntryBytes = 192;

// The text of a char array of the pack's entry, up to its zero.
std::string PackText(const std::vector<uint8_t>& block, size_t at, size_t bytes) {
  const char* start = reinterpret_cast<const char*>(block.data() + at);
  return std::string(start, strnlen(start, bytes));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: scripttable_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("scripttable") == 0) {
    std::printf("scripttable_check: skipped (no pack under %s or no scripttable assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t entries = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "scripttable") continue;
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
    if (!native::assets::kLoaderScripttable.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto* record = static_cast<const actorMindScriptTableEntry_s*>(loaded.data);
    const uint32_t count = native::actor::actorMindScriptTableCountEntries(record);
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
      } members[] = {{"name", record[i].name, 0, 64}, {"scriptAid", record[i].scriptAid, 64, 128}};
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

  std::printf("scripttable_check: %u of %u script tables the same as the pack (%llu entries, %llu values compared)\n", same, assets, static_cast<unsigned long long>(entries), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("scripttable_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
