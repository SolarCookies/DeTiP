// cutscene_check: the installed cutscenes, as the cutscene loader gives them to the game (the native record
// db::dbCutscene_s with its cameras and objects, each object's animation an anim::animBase, game/db/db_types.h),
// against what stage 1 reads from the game's own pack (docs/native_install.md 10, Adding an asset type; the converter is
// install/converters/cutscene.cpp, the loader assets/loaders/cutscene.cpp).
//
// Stage 1's cutscene player reads a cutscene in place: its camera count (+2), object count (+3), length (+4), its
// cameras (+8, 0x70 bytes each: the camera's nine float streams from +4, each its key count, duration and keys, the
// lens the eighth and the aspect the ninth) and its objects (+12, 20 bytes each: the name a pointer at +0, the
// animation asset at +8, the model scale +12, the tag +16, the flags +17), and plays each object's animation through
// the anim library. So for every cutscene asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, and compares with the
// record: the head (and numFrames, +0), every camera's name and every stream's key count, duration and keys, every
// object's name, model scale, tag and flags, and each object's animation against the animation asset its pointer
// starts, as anim_check compares an animation asset (tests/anim_compare.h: the header, the pose, the symbol tables,
// the LOD table, the root motion and every frame of both streams as stage 1's codec decodes them). Floats by their bits.
//
// Usage: cutscene_check <game folder holding Beta> <install content folder> [<first n assets>]. Exits 0 when everything
// matches, 1 when anything differs, 77 (skipped, for ctest) when the game folder or the install has no cutscene assets.

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <optional>
#include <string>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/db/db_types.h"
#include "install/asset_reader.h"
#include "lib/anim/anim_types.h"
#include "tests/anim_compare.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderCutscene;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace db = detip::native::db;
namespace an = detip::native::anim;

using tests::anim_compare::Compare;

constexpr int kSkipped = 77;

// dbCutscene_s as the pack lays it out (stage 1 and the cutscene player's offsets).
constexpr uint32_t kNumFrames = 0, kNumCameras = 2, kNumAnimations = 3, kDuration = 4, kCameras = 8, kAnimations = 12;
constexpr uint32_t kCameraBytes = 0x70, kCameraStreams = 4, kStreamBytes = 12, kStreamDuration = 4, kStreamKeys = 8;
constexpr uint32_t kAnimationBytes = 20, kAnimationAsset = 8, kModelScale = 12, kTag = 16, kFlags = 17;

// The caff's asset whose .data a pointer slot of the cutscene points at the start of; none for anything else.
std::optional<uint32_t> AnimationAsset(const install::Caff& caff, const install::AssetReader& r, uint32_t slot) {
  const std::optional<install::AssetReader::Target> target = r.Pointer(slot);
  for (uint32_t a = 1; target && target->offset == 0 && a < caff.assets.size(); ++a) {
    if (caff.assets[a].data_section == target->section) return a;
  }
  return std::nullopt;
}

void CompareStream(Compare& compare, const install::AssetReader& r, uint32_t at, const db::dbFloatStream_s& stream) {
  const uint32_t keys = r.U16(at);
  compare.Int("stream numKeys", stream.numKeys, keys);
  compare.Float("stream duration", stream.duration, r.F32(at + kStreamDuration));
  const std::optional<uint32_t> from = r.DataPointer(at + kStreamKeys);
  if (keys != 0 && (!from || stream.keys == nullptr)) {
    compare.failures.Fail("%s: a stream of %u keys without them", compare.asset, keys);
    return;
  }
  for (uint32_t k = 0; k < keys && k < stream.numKeys; ++k) compare.Float("stream key", stream.keys[k], r.F32(*from + 4 * k));
}

void CompareCutscene(Compare& compare, const install::Caff& caff, const db::dbCutscene_s& cutscene) {
  const install::AssetReader r(caff, 0);
  compare.Int("numFrames", cutscene.numFrames, r.U16(kNumFrames));
  compare.Int("numCameras", cutscene.numCameras, r.U8(kNumCameras));
  compare.Int("numAnimations", cutscene.numAnimations, r.U8(kNumAnimations));
  compare.Float("duration", cutscene.duration, r.F32(kDuration));

  const uint32_t cameras = std::min<uint32_t>(cutscene.numCameras, r.U8(kNumCameras));
  const uint32_t camerasAt = r.DataPointer(kCameras).value_or(0);
  for (uint32_t c = 0; c < cameras; ++c) {
    const uint32_t at = camerasAt + c * kCameraBytes;
    const db::dbCamera_s& camera = cutscene.cameras[c].camera;
    compare.Text("camera name", cutscene.cameras[c].name, r.StringAt(at));
    const db::dbFloatStream_s* const streams[] = {&camera.position[0], &camera.position[1], &camera.position[2], &camera.rotation[0], &camera.rotation[1], &camera.rotation[2], &camera.rotation[3], &camera.lens, &camera.aspect};
    for (uint32_t s = 0; s < std::size(streams); ++s) CompareStream(compare, r, at + kCameraStreams + s * kStreamBytes, *streams[s]);
  }

  const uint32_t animations = std::min<uint32_t>(cutscene.numAnimations, r.U8(kNumAnimations));
  const uint32_t animationsAt = r.DataPointer(kAnimations).value_or(0);
  for (uint32_t i = 0; i < animations; ++i) {
    const uint32_t at = animationsAt + i * kAnimationBytes;
    const db::dbCutsceneAnimation_s& object = cutscene.animations[i];
    compare.Text("object name", object.name, r.StringAt(at));
    compare.Float("object modelScale", object.modelScale, r.F32(at + kModelScale));
    compare.Int("object tag", object.tag, r.U8(at + kTag));
    compare.Int("object flags", object.flags, r.U8(at + kFlags));
    const std::optional<uint32_t> asset = AnimationAsset(caff, r, at + kAnimationAsset);
    if (!asset || object.asset == nullptr) {
      compare.failures.Fail("%s: object %u has no animation", compare.asset, i);
      continue;
    }
    tests::anim_compare::CompareAnim(compare, install::AssetReader(caff, *asset), *static_cast<const an::animBase*>(object.asset.get()));
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: cutscene_check <game folder holding Beta> <install content folder> [<first n assets>]\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  const uint32_t limit = argc > 3 ? static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)) : 0;
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("cutscene") == 0) {
    std::printf("cutscene_check: skipped (no pack under %s or no cutscene assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0, objects = 0, cameras = 0;
  uint64_t values = 0;
  for (uint32_t row_index = 0; row_index < index.Count(); ++row_index) {
    const native::assets::IndexRow& row = index.Row(row_index);
    if (row.type != "cutscene") continue;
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
    if (!native::assets::kLoaderCutscene.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const int before = failures.Count();
    const auto& cutscene = *static_cast<const db::dbCutscene_s*>(loaded.data);
    Compare compare{failures, asset};
    CompareCutscene(compare, *caff, cutscene);
    objects += cutscene.numAnimations;
    cameras += cutscene.numCameras;
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("cutscene_check: %u of %u cutscenes the same as the pack (%u objects and their animations, %u cameras; %llu values compared)\n", same, assets, objects, cameras, static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("cutscene_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
