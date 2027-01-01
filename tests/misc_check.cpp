// misc_check: the installed misc assets, as the misc loader gives them to the game (each kind's native record, the
// generic record for the assets no reader of game reads yet), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type, and 10.4, Misc as native records; the converter is
// install/converters/misc.cpp, the loader assets/loaders/misc.cpp with its kinds in loaders/misc/).
//
// Stage 1 reads a misc asset in place: its .data, big endian, through each reader's record layout. So for every misc
// asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin with the installer's caff
// reader (tests/pack_reader.h), loads content/misc/<name>.json through the loader, and compares the record the
// game gets with the pack, kind by kind and field by field: each member at the offset stage 1's reader reads it from
// (written here from the readers' layouts), words and floats big endian (floats by their bits), bytes and halfwords at
// their width, texts up to their NUL within their room, aids and colours as their bytes. The record streams (speech
// events, shapes, store globals, credits, challenge requirements, the directed priorities) are walked by their sizes
// as stage 1 walks them, and each list's length is compared too. An asset of a kind with no record keeps the generic
// record: each of its fields is compared at its place with the json's own type.
//
// Usage: misc_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no misc assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/misc/misc_kinds.h"
#include "game/asset/asset_misc_types.h"
#include "tests/misc/misc_check.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderMisc;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace misc = detip::tests::misc;
using native::asset::assetMiscField_s;
using native::asset::assetMiscRecord_s;
using native::asset::assetMiscType_e;

constexpr int kSkipped = 77;

// The kinds' checks, found by the json's kind.
const misc::KindCheck* FindCheck(std::string_view kind) {
  using Table = std::span<const misc::KindCheck> (*)();
  static constexpr Table kFamilies[] = {
      misc::ChecksAsset, misc::ChecksGameRef, misc::ChecksPinata, misc::ChecksPlayer, misc::ChecksGarden, misc::ChecksTraps, misc::ChecksLive, misc::ChecksAudio, misc::ChecksCursor, misc::ChecksCursorCamera, misc::ChecksUiShop, misc::ChecksUiStarMenu, misc::ChecksUiBubble, misc::ChecksUiAlert, misc::ChecksUiFrontend, misc::ChecksUiLoadingBorder, misc::ChecksUiPincam, misc::ChecksUiHowTo, misc::ChecksUiCompetition, misc::ChecksUiBag, misc::ChecksUiButtonMenu, misc::ChecksUiPartyMap, misc::ChecksUiVideo, misc::ChecksEntityBody, misc::ChecksEntityCocoon, misc::ChecksEntityStore, misc::ChecksEntityCredits, misc::ChecksEntityAchievements, misc::ChecksEntityMate, misc::ChecksEntityRace, misc::ChecksTable, misc::ChecksSupportSweet, misc::ChecksSupportAnimal, misc::ChecksSupportLabel, misc::ChecksSupportFight, misc::ChecksSupportObstacles, misc::ChecksSupportAvatar, misc::ChecksChallenge, misc::ChecksAward, misc::ChecksPinataScript, misc::ChecksUiAvatar, misc::ChecksStrategy, misc::ChecksWeather, misc::ChecksBif,
  };
  for (const Table family : kFamilies) {
    for (const misc::KindCheck& check : family()) {
      if (check.kind == kind) {
        return &check;
      }
    }
  }
  return nullptr;
}

// The bytes a value of the generic record's type takes on the console.
uint32_t WidthOf(assetMiscType_e type) {
  switch (type) {
    case assetMiscType_e::kU8:
    case assetMiscType_e::kI8:
    case assetMiscType_e::kChar:
    case assetMiscType_e::kBytes: return 1;
    case assetMiscType_e::kU16:
    case assetMiscType_e::kI16: return 2;
    case assetMiscType_e::kAid: return 8;
    default: return 4;
  }
}

// A generic record (a kind with no record of its own): each field at its place, in the json's order, with its type.
void CheckGeneric(misc::Check& c, const assetMiscRecord_s& record) {
  size_t at = 0;
  for (const assetMiscField_s& field : record.fields) {
    const uint32_t width = WidthOf(field.type);
    switch (field.type) {
      case assetMiscType_e::kChar: c.T(at, field.count, field.text, field.name); break;
      case assetMiscType_e::kBytes: c.Bytes(at, reinterpret_cast<const uint8_t*>(field.text.data()), field.count, field.name); break;
      case assetMiscType_e::kAid:
        for (uint32_t i = 0; i < field.count; ++i) c.A(at + i * 8, field.aids.data() + i * 8, field.name);
        break;
      case assetMiscType_e::kRgba:
        for (uint32_t i = 0; i < field.count; ++i) c.U32(at + i * 4, field.words[i], field.name);
        break;
      default:
        for (uint32_t i = 0; i < field.count; ++i) {
          const size_t value = at + i * width;
          if (width == 1) c.U8(value, static_cast<uint8_t>(field.words[i]), field.name);
          else if (width == 2) c.U16(value, static_cast<uint16_t>(field.words[i]), field.name);
          else c.U32(value, field.words[i], field.name);
        }
        break;
    }
    at += size_t(width) * field.count;
  }
  c.Count("bytes the fields take", c.Size(), at);
}

// The json's kind of an installed misc asset.
std::string KindOf(const fs::path& file) {
  const std::optional<std::vector<uint8_t>> text = tests::ReadFile(file);
  if (!text) {
    return {};
  }
  const std::string_view json(reinterpret_cast<const char*>(text->data()), text->size());
  const size_t key = json.find("\"kind\": \"");
  if (key == std::string_view::npos) {
    return {};
  }
  const size_t start = key + 9;
  return std::string(json.substr(start, json.find('"', start) - start));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: misc_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("misc") == 0) {
    std::printf("misc_check: skipped (no pack under %s or no misc assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }
  tests::Failures failures;
  std::map<std::string, uint32_t> kinds;
  std::map<std::string, uint32_t> unchecked;
  uint32_t assets = 0;
  uint32_t generic = 0;
  uint64_t values = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "misc") {
      continue;
    }
    ++assets;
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
    if (!native::assets::kLoaderMisc.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const std::string kind = KindOf(file);
    misc::Check c(row.name, kind, *block, failures);
    if (const misc::KindCheck* check = FindCheck(kind)) {
      check->check(c, loaded.data);
      ++kinds[kind];
    } else if (native::assets::misc::FindMiscKind(kind) != nullptr) {
      // A kind the loader fills as its native record that no check here reads yet: loaded, not compared.
      ++unchecked[kind];
    } else {
      CheckGeneric(c, *static_cast<const assetMiscRecord_s*>(loaded.data));
      ++generic;
    }
    values += c.Values();
    if (loaded.release != nullptr) {
      loaded.release(loaded.data);
    }
  }
  std::printf("misc: %u assets, %u read as the native records of %zu kinds, %u as the generic record; %llu values compared with the pack\n", assets, assets - generic, kinds.size(), generic, static_cast<unsigned long long>(values));
  for (const auto& [kind, count] : kinds) {
    std::printf("  %s: %u\n", kind.c_str(), count);
  }
  if (!unchecked.empty()) {
    std::printf("misc: %zu kinds read as native records with no check yet (loaded, not compared):\n", unchecked.size());
    for (const auto& [kind, count] : unchecked) {
      std::printf("  %s: %u\n", kind.c_str(), count);
    }
  }
  if (failures.Count() > 0) {
    std::printf("misc_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("misc_check: all match\n");
  return 0;
}
