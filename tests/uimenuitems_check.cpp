// uimenuitems_check: the installed UI menu items assets, as the uimenuitems loader gives them to the game (the native
// record db::dbUIMenuItems_s, game/db/db_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/uimenuitems.cpp, the
// loader assets/loaders/uimenuitems.cpp).
//
// Stage 1's readers step an asset's op codes in place: the size at +0 (rounded up to 8 to the next), the kind at +4,
// a Null kind ending it. The shops' list (uiGameShopUnlockablesManagerInstCreateUnlockedList) reads a word at +8 (the
// tag, class, ticket, service or obstacle) or a tag group's aid at +8; the avatar info screen
// (AvatarInfo::_MeUpdateInterfaceWithItems) reads the tab's id at +8, its icon's aid at +16 and its text key, a NUL
// ended string, at +24. So for every uimenuitems asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, steps it as those
// readers do, loads content/uimenuitems/<name>.json through the loader, and compares item by item: the count, each
// kind, and the members of its kind against the values at the offsets stage 1 reads them.
//
// Usage: uimenuitems_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no uimenuitems assets.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/db/db_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderUimenuitems;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace db = detip::native::db;

constexpr int kSkipped = 77;
constexpr size_t kMaxItems = 1024;

// An op code of the pack: its kind and where its body starts in the asset.
struct OpCode {
  int32_t kind = 0;
  size_t at = 0;
  uint32_t size = 0;
};

// The op codes as stage 1 steps them, until the Null one. None when they run past the asset.
std::optional<std::vector<OpCode>> PackScript(const std::vector<uint8_t>& block) {
  std::vector<OpCode> ops;
  for (size_t at = 0; ops.size() < kMaxItems;) {
    if (block.size() < at || block.size() - at < 8) return std::nullopt;
    const uint32_t size = install::LoadBigU32(block.data() + at);
    const int32_t kind = int32_t(install::LoadBigU32(block.data() + at + 4));
    if (kind == 0) return ops;
    if (block.size() - at < size) return std::nullopt;
    ops.push_back({kind, at, size});
    at += (size + 7u) & ~size_t(7);
  }
  return std::nullopt;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: uimenuitems_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("uimenuitems") == 0) {
    std::printf("uimenuitems_check: skipped (no pack under %s or no uimenuitems assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0, items = 0, members = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "uimenuitems") continue;
    ++assets;
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    const std::optional<std::vector<OpCode>> script = block ? PackScript(*block) : std::nullopt;
    if (!script) {
      failures.Fail("%s: not read from the pack, or its op codes run past the asset", row.name.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderUimenuitems.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const db::dbUIMenuItems_s*>(loaded.data);
    const int before = failures.Count();
    if (record.items.size() != script->size()) failures.Fail("%s: the loader gives %zu items, the pack %zu", row.name.c_str(), record.items.size(), script->size());
    for (size_t n = 0; n < script->size() && n < record.items.size(); ++n) {
      const OpCode& op = (*script)[n];
      const db::dbUIMenuItem_s& item = record.items[n];
      const uint8_t* body = block->data() + op.at;
      ++items;
      if (item.itemEnum != op.kind) {
        failures.Fail("%s: item %zu is of kind %d, the pack's %d", row.name.c_str(), n, item.itemEnum, op.kind);
        continue;
      }
      const auto word = [&](size_t offset, int32_t value, const char* member) {
        ++members;
        if (op.size < offset + 4 || int32_t(install::LoadBigU32(body + offset)) != value) failures.Fail("%s: item %zu's %s is %d, the pack's %d", row.name.c_str(), n, member, value, op.size >= offset + 4 ? int32_t(install::LoadBigU32(body + offset)) : 0);
      };
      const auto aid = [&](size_t offset, const uint8_t* value, const char* member) {
        ++members;
        if (op.size < offset + 8 || tests::AidOf(value) != tests::AidOf(body + offset)) failures.Fail("%s: item %zu's %s is %016llx, the pack's other", row.name.c_str(), n, member, static_cast<unsigned long long>(tests::AidOf(value)));
      };
      switch (op.kind) {
        case db::dbUIMenuItem_PinataShopItem:
        case db::dbUIMenuItem_PinataShopIgnoreItem: word(8, item.tagDb, "tagDb"); break;
        case db::dbUIMenuItem_PinataShopClass: word(8, item.tagClass, "tagClass"); break;
        case db::dbUIMenuItem_PinataTinkerTicket:
        case db::dbUIMenuItem_PinataHunterService: word(8, item.type, "type"); break;
        case db::dbUIMenuItem_PinataShopObstacle: word(8, item.obstacle, "obstacle"); break;
        case db::dbUIMenuItem_PinataShopTagGroup: aid(8, item.tagGroup, "tagGroup"); break;
        case db::dbUIMenuItem_PinataAvatarInfoTab: {
          word(8, item.type, "type");
          aid(16, item.texture, "texture");
          ++members;
          const char* text = reinterpret_cast<const char*>(body + 24);
          if (op.size < 24 || item.loctextEntry != std::string(text, strnlen(text, op.size - 24))) failures.Fail("%s: item %zu's loctextEntry is \"%s\", the pack's other", row.name.c_str(), n, item.loctextEntry.c_str());
          break;
        }
        default: break;
      }
    }
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("uimenuitems: %u assets, %u the same as the pack item by item, %u items, %u members compared\n", assets, same, items, members);
  if (failures.Count() > 0) {
    std::printf("uimenuitems_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("uimenuitems_check: all match\n");
  return 0;
}
