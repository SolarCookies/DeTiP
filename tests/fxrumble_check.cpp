// fxrumble_check: the installed fx rumble assets, as the fxrumble loader gives them to the game (the native record
// pad::dbPadRumble_s, game/pad/pad_types.h), against what stage 1 reads from the game's own pack (docs/native_install.md
// 10, Adding an asset type; the converter is install/converters/fxrumble.cpp, the loader
// assets/loaders/fxrumble.cpp).
//
// Stage 1's padHardwareRumbleExecAsset, meRumbleTick and meCalcDistanceLevel read the asset in place: its time at +0,
// two 108 byte motors from +4 (timeLine at +0, inOutFade at +40, osc min, max, rate and phase at +80 to +92, prim
// innerRadius, outerRadius and speed at +96 to +104) and localEffect at +220. So for every fxrumble asset of the
// install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with
// the installer's caff reader, loads content/fxrumble/<name>.json through the loader, and compares every value there by
// its bits.
//
// Usage: fxrumble_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no fxrumble assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/pad/pad_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderFxrumble;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace pad = detip::native::pad;

constexpr int kSkipped = 77;
constexpr uint32_t kAssetBytes = 224, kMotorsAt = 4, kMotorBytes = 108, kKeys = 10, kLocalEffectAt = 220;

// A word of the record against the pack's word at `at`.
template <typename T>
bool Same(T value, const std::vector<uint8_t>& block, uint32_t at) {
  return std::bit_cast<uint32_t>(value) == install::LoadBigU32(block.data() + at);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: fxrumble_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("fxrumble") == 0) {
    std::printf("fxrumble_check: skipped (no pack under %s or no fxrumble assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "fxrumble") continue;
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
    if (!native::assets::kLoaderFxrumble.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& rumble = *static_cast<const pad::dbPadRumble_s*>(loaded.data);
    const int before = failures.Count();
    const auto check = [&](const std::string& what, auto value, uint32_t at) {
      ++values;
      if (!Same(value, *block, at)) failures.Fail("%s: %s differs from the pack's +%u", asset, what.c_str(), at);
    };
    check("time", rumble.time, 0);
    check("localEffect", rumble.localEffect, kLocalEffectAt);
    for (uint32_t m = 0; m < static_cast<uint32_t>(pad::kRumbleMotors); ++m) {
      const pad::dbPadRumble_Motor_s& motor = rumble.motors[m];
      const uint32_t base = kMotorsAt + m * kMotorBytes;
      const std::string name = "motor " + std::to_string(m) + " ";
      for (uint32_t k = 0; k < kKeys; ++k) {
        check(name + "timeLine[" + std::to_string(k) + "]", motor.timeLine[k], base + 4 * k);
        check(name + "inOutFade[" + std::to_string(k) + "]", motor.inOutFade[k], base + 40 + 4 * k);
      }
      check(name + "osc.min", motor.osc.min, base + 80);
      check(name + "osc.max", motor.osc.max, base + 84);
      check(name + "osc.rate", motor.osc.rate, base + 88);
      check(name + "osc.phase", motor.osc.phase, base + 92);
      check(name + "prim.innerRadius", motor.prim.innerRadius, base + 96);
      check(name + "prim.outerRadius", motor.prim.outerRadius, base + 100);
      check(name + "prim.speed", motor.prim.speed, base + 104);
    }
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("fxrumble_check: %u of %u fxrumble assets the same as the pack (%llu values compared)\n", same, assets, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("fxrumble_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
