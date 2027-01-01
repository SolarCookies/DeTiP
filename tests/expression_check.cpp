// expression_check: the installed expression assets, as the expression loader gives them to the game (the native
// records pinatajuice::pinatajuiceExpressionParams_s for the expression params, avatar::avatarExpressionDatabaseAsset_s
// for the expression databases), against what stage 1 reads from the game's own pack (docs/native_install.md 10, Adding
// an asset type; the converter is install/converters/expression.cpp, the loader
// assets/loaders/expression.cpp).
//
// Stage 1's pinatajuiceExpressionSetupParams reads the params in place: the nine expressions from +8, 16 bytes each, an
// expression's database aid at +0 and its blend time at +8 (the speech gap's range, GabbleTime, at +0 and +4). Its
// avatarExpressionConstruct counts a database's pairs as the asset's size over 8 and reads each pair's morph target
// (+0) and weight (+4). So for every expression asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, loads
// content/expression/<name>.json through the loader, and compares the record's members with those values (floats by
// their bits, aids as their 8 bytes); a database's pair count with stage 1's.
//
// Usage: expression_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no expression assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/avatar/avatar_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderExpression;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;

constexpr int kSkipped = 77;
constexpr std::string_view kParamsPrefix = "aid_expression_pinata_bodyparams_";
constexpr uint32_t kParamsBytes = 152, kExpressionsAt = 8, kExpressionBytes = 16, kPairBytes = 8;

struct Compare {
  const std::vector<uint8_t>& block;
  tests::Failures& failures;
  const char* asset;
  uint64_t values = 0;

  void Float(const std::string& name, uint32_t offset, float got) {
    ++values;
    const uint32_t wanted = install::LoadBigU32(block.data() + offset);
    if (std::bit_cast<uint32_t>(got) != wanted) failures.Fail("%s: %s is %.9g, the pack's %.9g", asset, name.c_str(), got, std::bit_cast<float>(wanted));
  }
  void Int(const std::string& name, uint32_t offset, int32_t got) {
    ++values;
    const int32_t wanted = static_cast<int32_t>(install::LoadBigU32(block.data() + offset));
    if (got != wanted) failures.Fail("%s: %s is %d, the pack's %d", asset, name.c_str(), got, wanted);
  }
  void Aid(const std::string& name, uint32_t offset, const uint8_t* got) {
    ++values;
    if (tests::AidOf(got) != tests::Pack::BigU64(block.data() + offset)) failures.Fail("%s: %s is %016llx, the pack's %016llx", asset, name.c_str(), static_cast<unsigned long long>(tests::AidOf(got)), static_cast<unsigned long long>(tests::Pack::BigU64(block.data() + offset)));
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: expression_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("expression") == 0) {
    std::printf("expression_check: skipped (no pack under %s or no expression assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0, params = 0, databases = 0;
  uint64_t values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "expression") continue;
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
    if (!native::assets::kLoaderExpression.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    Compare compare{*block, failures, asset};
    if (row.name.starts_with(kParamsPrefix)) {
      ++params;
      const auto& record = *static_cast<const native::pinatajuice::pinatajuiceExpressionParams_s*>(loaded.data);
      if (block->size() != kParamsBytes) {
        failures.Fail("%s: the pack's params are %zu bytes, not %u", asset, block->size(), kParamsBytes);
      } else {
        compare.Float("GabbleTime.flMin", 0, record.GabbleTime.flMin);
        compare.Float("GabbleTime.flMax", 4, record.GabbleTime.flMax);
        for (uint32_t i = 0; i < native::pinatajuice::kExpressionAnimCount; ++i) {
          const native::avatar::avatarExpressionParams_s& expression = record.*native::pinatajuice::kExpressionParams[i];
          const std::string name = native::pinatajuice::kExpressionParamNames[i];
          compare.Aid(name + ".dataAid", kExpressionsAt + i * kExpressionBytes, expression.aid);
          compare.Float(name + ".blendTime", kExpressionsAt + i * kExpressionBytes + 8, expression.blendTime);
        }
      }
    } else {
      ++databases;
      const auto& record = *static_cast<const native::avatar::avatarExpressionDatabaseAsset_s*>(loaded.data);
      const size_t count = block->size() / kPairBytes;  // stage 1: assetManGetSize >> 3
      if (record.values.size() != count) {
        failures.Fail("%s: %zu pairs, the pack's %zu", asset, record.values.size(), count);
      } else {
        for (size_t i = 0; i < count; ++i) {
          compare.Int(std::format("values[{}].blendShapeId", i), static_cast<uint32_t>(i * kPairBytes), record.values[i].blendShapeId);
          compare.Float(std::format("values[{}].value", i), static_cast<uint32_t>(i * kPairBytes + 4), record.values[i].value);
        }
      }
    }
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("expression_check: %u of %u expression assets the same as the pack (%u params, %u databases, %llu values compared)\n", same, assets, params, databases, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("expression_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
