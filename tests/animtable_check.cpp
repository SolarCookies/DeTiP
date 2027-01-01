// animtable_check: the installed anim table assets, as the animtable loader gives them to the game (the native record
// anim::animTableAsset_s, game/anim/anim_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/animtable.cpp, the
// loader assets/loaders/animtable.cpp).
//
// Stage 1's animTableInitAsset points the asset's entries at the 340 byte entries following its 16 byte header and its
// aliases at the 128 byte aliases after them; meBuildTable then reads each entry in place: the label (+0, 64 bytes),
// the animation's and event table's names (+64 and +192, 128 bytes each), the four floats (+320 to +332) and the four
// modes (+336 to +339, signed bytes). So for every animtable asset of the install's index.csv this reads the asset's
// caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, reads it as
// those do, loads content/animtable/<name>.json through the loader, and compares the counts and every entry and alias
// member by member (text up to its zero, floats by their bits).
//
// Usage: animtable_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no animtable assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/anim/anim_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderAnimtable;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace an = detip::native::anim;

constexpr int kSkipped = 77;
constexpr uint32_t kHeaderBytes = 16, kEntryBytes = 340, kAliasBytes = 128;

// A record's members against the pack's bytes of it.
struct Compare {
  const uint8_t* record;
  tests::Failures& failures;
  const char* asset;
  const char* list;
  size_t index;
  uint64_t values = 0;

  void Text(const char* name, uint32_t offset, uint32_t bytes, const char* got) {
    ++values;
    const std::string wanted(reinterpret_cast<const char*>(record + offset), strnlen(reinterpret_cast<const char*>(record + offset), bytes));
    if (wanted != got) failures.Fail("%s: %s %zu %s is \"%s\", the pack's \"%s\"", asset, list, index, name, got, wanted.c_str());
  }
  void Float(const char* name, uint32_t offset, float got) {
    ++values;
    const uint32_t wanted = install::LoadBigU32(record + offset);
    if (std::bit_cast<uint32_t>(got) != wanted) failures.Fail("%s: %s %zu %s is %.9g, the pack's %.9g", asset, list, index, name, got, std::bit_cast<float>(wanted));
  }
  void Byte(const char* name, uint32_t offset, int8_t got) {
    ++values;
    const int8_t wanted = static_cast<int8_t>(record[offset]);
    if (got != wanted) failures.Fail("%s: %s %zu %s is %d, the pack's %d", asset, list, index, name, got, wanted);
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: animtable_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("animtable") == 0) {
    std::printf("animtable_check: skipped (no pack under %s or no animtable assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t entries = 0, aliases = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "animtable") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block || block->size() < kHeaderBytes) {
      failures.Fail("%s: not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderAnimtable.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const an::animTableAsset_s*>(loaded.data);
    const int before = failures.Count();

    // The counts as stage 1 reads them, and the lists where animTableInitAsset points them.
    const int32_t numEntries = static_cast<int32_t>(install::LoadBigU32(block->data()));
    const int32_t numAliases = static_cast<int32_t>(install::LoadBigU32(block->data() + 8));
    const size_t aliasesAt = kHeaderBytes + size_t(numEntries) * kEntryBytes;
    if (numEntries < 0 || numAliases < 0 || aliasesAt + size_t(numAliases) * kAliasBytes > block->size()) {
      failures.Fail("%s: the pack's lists run past its end", asset);
    } else if (record.entries.size() != size_t(numEntries) || record.aliases.size() != size_t(numAliases)) {
      failures.Fail("%s: %zu entries and %zu aliases, the pack's %d and %d", asset, record.entries.size(), record.aliases.size(), numEntries, numAliases);
    } else {
      for (size_t i = 0; i < record.entries.size(); ++i) {
        const an::animTableAssetEntry_s& entry = record.entries[i];
        Compare compare{block->data() + kHeaderBytes + i * kEntryBytes, failures, asset, "entry", i};
        compare.Text("label", 0, 64, entry.label);
        compare.Text("animName", 64, 128, entry.animName);
        compare.Text("eventTableName", 192, 128, entry.eventTableName);
        compare.Float("animDuration", 320, entry.animDuration);
        compare.Float("cycleStart", 324, entry.cycleStart);
        compare.Float("tweenTime", 328, entry.tweenTime);
        compare.Float("fadeTime", 332, entry.fadeTime);
        compare.Byte("playMode", 336, entry.playMode);
        compare.Byte("terminateMode", 337, entry.terminateMode);
        compare.Byte("blendMode", 338, entry.blendMode);
        compare.Byte("stream", 339, entry.stream);
        values += compare.values;
      }
      for (size_t i = 0; i < record.aliases.size(); ++i) {
        const an::animTableAlias_s& alias = record.aliases[i];
        Compare compare{block->data() + aliasesAt + i * kAliasBytes, failures, asset, "alias", i};
        compare.Text("label", 0, 64, alias.label);
        compare.Text("aliasedTo", 64, 64, alias.aliasedTo);
        values += compare.values;
      }
      entries += record.entries.size();
      aliases += record.aliases.size();
    }
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("animtable_check: %u of %u animtable assets the same as the pack (%llu entries, %llu aliases, %llu values compared)\n", same, assets, static_cast<unsigned long long>(entries), static_cast<unsigned long long>(aliases), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("animtable_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
