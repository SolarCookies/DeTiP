// fxcamshake_check: the installed fx camera shake assets, as the fxcamshake loader gives them to the game (the native
// record cam::camShakeDb_s, game/cam/cam_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/fxcamshake.cpp, the
// loader assets/loaders/fxcamshake.cpp).
//
// Stage 1's camShakeExecAsset reads the 20 byte asset in place: the direction at +0, the power at +4, the decay at +8
// and the two radii at +12 and +16. So for every fxcamshake asset of the install's index.csv this reads the asset's caff
// from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, loads
// content/fxcamshake/<name>.json through the loader, and compares the five values by their bits.
//
// Usage: fxcamshake_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no fxcamshake assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/cam/cam_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderFxcamshake;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace cam = detip::native::cam;

constexpr int kSkipped = 77;
constexpr uint32_t kAssetBytes = 20;

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: fxcamshake_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("fxcamshake") == 0) {
    std::printf("fxcamshake_check: skipped (no pack under %s or no fxcamshake assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "fxcamshake") continue;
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
    if (!native::assets::kLoaderFxcamshake.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& shake = *static_cast<const cam::camShakeDb_s*>(loaded.data);
    const int before = failures.Count();
    const uint32_t got[5] = {std::bit_cast<uint32_t>(shake.direction), std::bit_cast<uint32_t>(shake.power), std::bit_cast<uint32_t>(shake.decay), std::bit_cast<uint32_t>(shake.radiusInner), std::bit_cast<uint32_t>(shake.radiusOuter)};
    const char* const names[5] = {"direction", "power", "decay", "radiusInner", "radiusOuter"};
    for (uint32_t i = 0; i < 5; ++i, ++values) {
      if (got[i] != install::LoadBigU32(block->data() + 4 * i)) failures.Fail("%s: %s differs from the pack's +%u", asset, names[i], 4 * i);
    }
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("fxcamshake_check: %u of %u fxcamshake assets the same as the pack (%llu values compared)\n", same, assets, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("fxcamshake_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
