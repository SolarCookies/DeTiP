// skeleton_check: the installed skeleton assets, as the skeleton loader gives them to the game (the native record
// skeleton::dbSkeleton_s, game/skeleton/skeleton_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/skeleton.cpp, the loader
// assets/loaders/skeleton.cpp).
//
// Stage 1's skeletonInstConstruct steps an asset's entries in place: the size at +0 (the step to the next), the type
// at +4, a type 0 entry ending the run, and each type's extra from +8 as the beta PDB lays it out
// (dbSkeletonExtra_JointLimits_s and the rest): the joint limits' jointRef, enables, limits, acceleration, top speed
// and effects mask, the offset's yaw, pitch and roll, the set rotation, the look at range's head, invert flag, yaw
// limits and distance. So for every skeleton asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, steps it as stage 1 does,
// loads content/skeleton/<name>.json through the loader, and compares entry by entry and member by member (floats by
// their bits). Every jointRef must also index the 77 entries of a model's joint map, which the native reader indexes
// with it.
//
// Usage: skeleton_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no skeleton assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/db/db_types.h"
#include "game/skeleton/skeleton_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderSkeleton;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace sk = detip::native::skeleton;

constexpr int kSkipped = 77;
constexpr size_t kMaxEntries = 4096;

// The pack's asset, and how a member is compared with it.
struct Compare {
  const std::vector<uint8_t>& block;
  tests::Failures& failures;
  const char* asset;
  size_t entry = 0;
  size_t at = 0;  // the entry's offset in the asset
  uint64_t values = 0;

  uint32_t Word(uint32_t offset) const { return install::LoadBigU32(block.data() + at + offset); }

  void Int(const char* name, uint32_t offset, int32_t got) {
    ++values;
    const int32_t wanted = static_cast<int32_t>(Word(offset));
    if (got != wanted) failures.Fail("%s: entry %zu %s is %d, the pack's %d", asset, entry, name, got, wanted);
  }
  void Unsigned(const char* name, uint32_t offset, uint32_t got) {
    ++values;
    if (got != Word(offset)) failures.Fail("%s: entry %zu %s is %u, the pack's %u", asset, entry, name, got, Word(offset));
  }
  void Float(const char* name, uint32_t offset, float got) {
    ++values;
    if (std::bit_cast<uint32_t>(got) != Word(offset)) failures.Fail("%s: entry %zu %s is %.9g, the pack's %.9g", asset, entry, name, got, std::bit_cast<float>(Word(offset)));
  }
  // A jointRef as stage 1 reads it, and one the native reader can index the joint map with.
  void JointRef(uint32_t offset, int32_t got) {
    Int("jointRef", offset, got);
    const int16_t index = static_cast<int16_t>(static_cast<uint16_t>(got));
    if (index < 0 || static_cast<uint32_t>(index) >= native::db::kJointMapReferences) failures.Fail("%s: entry %zu jointRef %d indexes past a model's %u joint map entries", asset, entry, got, native::db::kJointMapReferences);
  }

  template <typename JointLimits>
  void Limits(const JointLimits& limits) {
    JointRef(8, limits.jointRef);
    Int("enableYaw", 12, limits.enableYaw);
    Float("yawLimitMin", 16, limits.yawLimitMin);
    Float("yawLimitMax", 20, limits.yawLimitMax);
    Int("enablePitch", 24, limits.enablePitch);
    Float("pitchLimitMin", 28, limits.pitchLimitMin);
    Float("pitchLimitMax", 32, limits.pitchLimitMax);
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: skeleton_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("skeleton") == 0) {
    std::printf("skeleton_check: skipped (no pack under %s or no skeleton assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t entries = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "skeleton") continue;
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
    if (!native::assets::kLoaderSkeleton.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const sk::dbSkeleton_s*>(loaded.data);
    const int before = failures.Count();

    // The pack's entries, stepped as skeletonInstConstruct steps them, beside the record's.
    Compare compare{*block, failures, asset};
    size_t count = 0;
    for (size_t at = 0; count < kMaxEntries; ++count) {
      if (block->size() < at + 8) {
        failures.Fail("%s: the pack's entries run past its end", asset);
        break;
      }
      const uint32_t size = install::LoadBigU32(block->data() + at);
      const uint32_t type = install::LoadBigU32(block->data() + at + 4);
      if (type == 0) break;
      if (block->size() < at + size || size < 8) {
        failures.Fail("%s: the pack's entry at +%zu runs past its end", asset, at);
        break;
      }
      if (count >= record.entries.size()) {
        at += size;
        continue;
      }
      const sk::dbSkeletonEntry_s& entry = record.entries[count];
      compare.entry = count;
      compare.at = at;
      if (static_cast<uint32_t>(entry.type) != type) {
        failures.Fail("%s: entry %zu is of type %u, the pack's %u", asset, count, static_cast<uint32_t>(entry.type), type);
      } else {
        switch (entry.type) {
          case sk::dbSkeletonType_e::dbSkeleton_JointLimits:
            compare.Limits(entry.jointLimits);
            compare.Float("rotAcceleration", 36, entry.jointLimits.rotAcceleration);
            compare.Float("rotMaxSpeed", 40, entry.jointLimits.rotMaxSpeed);
            compare.Unsigned("effectsMask", 44, entry.jointLimits.effectsMask);
            break;
          case sk::dbSkeletonType_e::dbSkeleton_JointLimitsOffset:
            compare.Limits(entry.jointLimitsOffset);
            compare.Float("offset.yaw", 36, entry.jointLimitsOffset.offset.yaw);
            compare.Float("offset.pitch", 40, entry.jointLimitsOffset.offset.pitch);
            compare.Float("offset.roll", 44, entry.jointLimitsOffset.offset.roll);
            compare.Float("rotAcceleration", 48, entry.jointLimitsOffset.rotAcceleration);
            compare.Float("rotMaxSpeed", 52, entry.jointLimitsOffset.rotMaxSpeed);
            compare.Unsigned("effectsMask", 56, entry.jointLimitsOffset.effectsMask);
            break;
          case sk::dbSkeletonType_e::dbSkeleton_JointSet:
            compare.JointRef(8, entry.jointSet.jointRef);
            compare.Float("pitchR", 12, entry.jointSet.pitchR);
            compare.Float("yawR", 16, entry.jointSet.yawR);
            compare.Float("rollR", 20, entry.jointSet.rollR);
            compare.Unsigned("effectsMask", 24, entry.jointSet.effectsMask);
            break;
          case sk::dbSkeletonType_e::dbSkeleton_LookAtRange:
            compare.Int("head", 8, entry.lookAtRange.head);
            compare.Int("invertLookAt", 12, entry.lookAtRange.invertLookAt);
            compare.Float("yawLimitMin", 16, entry.lookAtRange.yawLimitMin);
            compare.Float("yawLimitMax", 20, entry.lookAtRange.yawLimitMax);
            compare.Float("maxDistance", 24, entry.lookAtRange.maxDistance);
            break;
          case sk::dbSkeletonType_e::dbSkeleton_JointKeepRotation:
            compare.JointRef(8, entry.jointKeepRotation.jointRef);
            break;
          case sk::dbSkeletonType_e::dbSkeleton_JointFreeze:
            compare.JointRef(8, entry.jointFreeze.jointRef);
            break;
          case sk::dbSkeletonType_e::dbSkeleton_Null:
            failures.Fail("%s: entry %zu is a Null entry before the end", asset, count);
            break;
        }
      }
      at += size;
    }
    if (count != record.entries.size()) failures.Fail("%s: %zu entries, the pack's %zu", asset, record.entries.size(), count);
    entries += count;
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("skeleton_check: %u of %u skeleton assets the same as the pack (%llu entries, %llu values compared)\n", same, assets, static_cast<unsigned long long>(entries), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("skeleton_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
