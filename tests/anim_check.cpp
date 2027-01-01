// anim_check: the installed animations, as the animation loader gives them to the game (the anim library's native
// record anim::animBase and what it points at, lib/anim/anim_types.h), against what stage 1 reads from the game's own
// pack (docs/native_install.md 10, Adding an asset type; the converter is install/animations.cpp, the loader
// assets/loaders/anim.cpp).
//
// Stage 1 reads an animation's header in place (animInitState, animSetSkeleton, the interpolation's frame step), its
// pose's joints and names (skeletonInitSkeleton, the symbol tables), its LOD table and scale inheritance bits, its root
// motion, and decodes its two bitstream streams with the bitstream codecs. So for every anim asset of the install's
// index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with the
// installer's caff reader, and compares with the record: the header's counts, duration and frame step, every joint of the
// pose (bind position, world position, parent, child, sibling, mirror, LOD byte, its index), every name of the four
// symbol tables, the LOD table, the scale inheritance bit of every joint, the root motion's base, flags, frame step and
// keys, and every frame of both streams: each joint's rotation x, y, z, translation offset and scale, each blend shape
// weight, as the codec decodes the frame (the installer's port of stage 1's decoder, install/anim/bitstream.h, which
// writes every frame's bits back identically), and which joints and weights the stream animates (the bits
// bitstreamDecompressAnimatedInfo gives) against the record's animated bits. Floats by their bits. The comparison is
// tests/anim_compare.h, which the cutscene check shares for its objects' animations.
//
// Usage: anim_check <game folder holding Beta> <install content folder> [<first n assets>]. Exits 0 when everything
// matches, 1 when anything differs, 77 (skipped, for ctest) when the game folder or the install has no anim assets.

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "install/asset_reader.h"
#include "lib/anim/anim_types.h"
#include "tests/anim_compare.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderAnim;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace an = detip::native::anim;

constexpr int kSkipped = 77;

using tests::anim_compare::Compare;
using tests::anim_compare::CompareAnim;

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: anim_check <game folder holding Beta> <install content folder> [<first n assets>]\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  const uint32_t limit = argc > 3 ? static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)) : 0;
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("anim") == 0) {
    std::printf("anim_check: skipped (no pack under %s or no anim assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t values = 0;
  for (uint32_t row_index = 0; row_index < index.Count(); ++row_index) {
    const native::assets::IndexRow& row = index.Row(row_index);
    if (row.type != "anim") continue;
    if (limit != 0 && assets >= limit) break;
    ++assets;
    const char* const asset = row.name.c_str();
    if (row.file.empty()) {
      failures.Fail("%s: not installed", asset);
      continue;
    }
    const std::optional<install::Caff> caff = pack.WholeCaff(row.aid);
    if (!caff || caff->assets.empty()) {
      failures.Fail("%s: not read from the pack", asset);
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderAnim.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    Compare compare{failures, asset};
    CompareAnim(compare, install::AssetReader(*caff, 0), *static_cast<const an::animBase*>(loaded.data));
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("anim_check: %u of %u animations the same as the pack (%llu values compared)\n", same, assets, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("anim_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
