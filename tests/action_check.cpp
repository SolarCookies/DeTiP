// action_check: the installed action assets, as the action loader gives them to the game (the action module's records,
// game/action/action_inst.h), against what stage 1 reads from the game's own pack (docs/native_install.md 10.4,
// Action; the converter is install/converters/action.cpp, the loader assets/loaders/action.cpp).
//
// Stage 1 copies an open action asset as it is: an abilities asset's 220 words into the juice's ability table, an
// interface asset's 23 aids to open each context's list asset, a list asset's 16 actions (four words each) into the
// juice's or a screen's action table. For every action asset of the install's index.csv this reads the asset from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, loads
// content/action/<name>.json through the loader, and compares every word and aid with the record's, and the asset's
// size with its kind's.
//
// Usage: action_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no action assets.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/action/action_inst.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderAction;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace act = detip::native::action;

constexpr int kSkipped = 77;

uint32_t BigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: action_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("action") == 0) {
    std::printf("action_check: skipped (no pack under %s or no action assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, abilities = 0, lists = 0, interfaces = 0;
  uint64_t values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "action") continue;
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
    if (!native::assets::kLoaderAction.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const uint8_t* const data = block->data();
    const auto word = [&](const char* what, uint32_t pack, uint32_t record) {
      ++values;
      if (pack != record) failures.Fail("%s %s: pack %u, record %u", asset, what, pack, record);
    };
    const auto size = [&](uint32_t wanted) {
      if (block->size() != wanted || loaded.dataSize != wanted) failures.Fail("%s: the pack's asset is %zu bytes, the record %u, the kind's %u", asset, block->size(), loaded.dataSize, wanted);
      return block->size() == wanted;
    };
    if (row.name.find("_abilities_") != std::string::npos) {
      ++abilities;
      const auto& record = *static_cast<const act::actionAbilities_s*>(loaded.data);
      for (uint32_t c = 0; size(sizeof(record)) && c < act::kActionCommands; ++c) word(act::kActionCommandNames[c], BigU32(data + 4 * c), record.entries[c].canDo);
    } else if (row.name.find("_interface_") != std::string::npos) {
      ++interfaces;
      const auto& record = *static_cast<const act::actionInterfaceAids_s*>(loaded.data);
      for (uint32_t c = 0; size(sizeof(record)) && c < act::kActionContexts; ++c) {
        ++values;
        if (std::memcmp(data + act::kActionAidBytes * c, record.lists[c], act::kActionAidBytes) != 0) failures.Fail("%s %s: the aids differ", asset, act::kActionContextNames[c]);
      }
    } else {
      ++lists;
      const auto& record = *static_cast<const act::actionList_s*>(loaded.data);
      for (uint32_t b = 0; size(sizeof(record)) && b < act::kActionButtons; ++b) {
        const uint8_t* const p = data + sizeof(act::actionInst_s) * b;
        const act::actionInst_s& inst = record.actions[b];
        const std::string where = act::kActionButtonNames[b];
        word((where + " command").c_str(), BigU32(p), static_cast<uint32_t>(inst.command));
        word((where + " trigger").c_str(), BigU32(p + 4), static_cast<uint32_t>(inst.trigger));
        word((where + " enabled").c_str(), BigU32(p + 8), inst.enabled);
        word((where + " modified").c_str(), BigU32(p + 12), inst.modified);
      }
    }
    loaded.release(loaded.data);
  }
  std::printf("action_check: %u assets (%u abilities, %u interfaces, %u lists), %llu values compared\n", assets, abilities, interfaces, lists, static_cast<unsigned long long>(values));
  std::printf("action_check: %d failed\n", failures.Count());
  return failures.Count() == 0 ? 0 : 1;
}
