// turningcircle_check: the installed turning circle assets, as the turningcircle loader gives them to the game (the
// native record turningcircle::turningCircleInst_s, game/turningcircle/turningcircle.h), against what stage 1 reads
// from the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/turningcircle.cpp, the loader assets/loaders/turningcircle.cpp).
//
// Stage 1's turningCircleGetRadiusData picks one of the asset's five 28 byte gaits in place (walk, run, tiptoe,
// swimslow, swimfast: the radius data at +0, +28, +56, +84, +112) and turningCircleGetRadiusForAnim reads its speed range
// (+0, +4) and its five radii (+8 to +24). So for every turningcircle asset of the install's index.csv this reads the
// asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, loads
// content/turningcircle/<name>.json through the loader, and compares every gait's seven floats by their bits.
//
// Usage: turningcircle_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1
// when anything differs, 77 (skipped, for ctest) when the game folder or the install has no turningcircle assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/turningcircle/turningcircle.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderTurningcircle;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace tc = detip::native::turningcircle;

constexpr int kSkipped = 77;
constexpr uint32_t kAssetBytes = 140, kGaitBytes = 28;

// Each gait: its name, the record's member and the offset stage 1 picks it at.
struct Gait {
  const char* name;
  tc::turningCircleRadius_s tc::turningCircleInst_s::*member;
  uint32_t at;
};
constexpr Gait kGaits[] = {{"walk", &tc::turningCircleInst_s::walk, 0}, {"run", &tc::turningCircleInst_s::run, 28}, {"tiptoe", &tc::turningCircleInst_s::tiptoe, 56}, {"swimslow", &tc::turningCircleInst_s::swimslow, 84}, {"swimfast", &tc::turningCircleInst_s::swimfast, 112}};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: turningcircle_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("turningcircle") == 0) {
    std::printf("turningcircle_check: skipped (no pack under %s or no turningcircle assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "turningcircle") continue;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    if (!block || block->size() != kAssetBytes) {
      failures.Fail("%s: not read from the pack, or not %u bytes", asset, kAssetBytes);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderTurningcircle.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& circles = *static_cast<const tc::turningCircleInst_s*>(loaded.data);
    const int before = failures.Count();
    for (const Gait& gait : kGaits) {
      const tc::turningCircleRadius_s& radius = circles.*gait.member;
      const float got[7] = {radius.animSpeedMin, radius.animSpeedMax, radius.radius[0], radius.radius[1], radius.radius[2], radius.radius[3], radius.radius[4]};
      for (uint32_t i = 0; i < 7; ++i, ++values) {
        const uint32_t wanted = install::LoadBigU32(block->data() + gait.at + 4 * i);
        if (std::bit_cast<uint32_t>(got[i]) != wanted) failures.Fail("%s: %s value %u is %.9g, the pack's %.9g", asset, gait.name, i, got[i], std::bit_cast<float>(wanted));
      }
    }
    static_assert(sizeof(kGaits) / sizeof(kGaits[0]) * kGaitBytes == kAssetBytes);
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("turningcircle_check: %u of %u turningcircle assets the same as the pack (%llu values compared)\n", same, assets, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("turningcircle_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
