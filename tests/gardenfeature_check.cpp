// gardenfeature_check: the installed garden feature assets, as the gardenfeature loader gives them to the game (the
// native record garden::gardenFeatureAsset_s, game/garden/garden_feature_types.h), against what stage 1 reads from the
// game's own pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/
// gardenfeature.cpp, the loader assets/loaders/gardenfeature.cpp).
//
// Stage 1's gardenFeatureInstAlloc steps an asset's features in place by each one's sizeOf (+0) until one whose
// opCodeEnum (+4) is 0, and the garden feature scene controller's meAddFeature reads each by its type: a surface's tag
// (+8), rasterStep (+12) and area (from +16: the rasterizer reads the count at +1016 and that many 20 byte points,
// each its position first), a tag's tag (+8), pos (+12) and pyr (+24), a tag group's tagGroupAid (+8, 128 bytes of
// text), pos (+136), pyr (+148) and onlyAddTagsNotAlreadyPresent (+160). So for every gardenfeature asset of the
// install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with
// the installer's caff reader, steps it as stage 1 does, loads content/gardenfeature/<name>.json through the loader, and
// compares feature by feature and member by member (floats by their bits): every point of an area, its yaw and spade
// word too (0 natively), and the cursor's fields after the count (0 natively).
//
// Usage: gardenfeature_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1
// when anything differs, 77 (skipped, for ctest) when the game folder or the install has no gardenfeature assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/garden/garden_feature_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderGardenfeature;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace garden = detip::native::garden;

constexpr int kSkipped = 77;
constexpr size_t kMaxFeatures = 4096;
constexpr uint32_t kAreaAt = 16, kPointBytes = 20, kCountAt = kAreaAt + kPointBytes * native::cursor::kCursorAreaMaxVertices;

// The pack's asset, and how a member is compared with it.
struct Compare {
  const std::vector<uint8_t>& block;
  tests::Failures& failures;
  const char* asset;
  size_t feature = 0;
  size_t at = 0;  // the feature's offset in the asset
  uint64_t values = 0;

  uint32_t Word(uint32_t offset) const { return install::LoadBigU32(block.data() + at + offset); }

  void Int(const char* name, uint32_t offset, int64_t got) {
    ++values;
    const int64_t wanted = static_cast<int32_t>(Word(offset));
    if (got != wanted && got != int64_t(Word(offset))) failures.Fail("%s: feature %zu %s is %lld, the pack's %lld", asset, feature, name, static_cast<long long>(got), static_cast<long long>(wanted));
  }
  void Float(const char* name, uint32_t offset, float got) {
    ++values;
    if (std::bit_cast<uint32_t>(got) != Word(offset)) failures.Fail("%s: feature %zu %s is %.9g, the pack's %.9g", asset, feature, name, got, std::bit_cast<float>(Word(offset)));
  }
  void Vec(const char* name, uint32_t offset, const native::ml::mlVec& got) {
    Float(name, offset, got.x);
    Float(name, offset + 4, got.y);
    Float(name, offset + 8, got.z);
  }
  void Rot(const char* name, uint32_t offset, const native::ml::mlRot_s& got) {
    Float(name, offset, got.p);
    Float(name, offset + 4, got.y);
    Float(name, offset + 8, got.r);
  }
  void Text(const char* name, uint32_t offset, const char* got, size_t size) {
    ++values;
    if (std::memcmp(got, block.data() + at + offset, size) != 0) failures.Fail("%s: feature %zu %s is \"%.*s\", the pack's \"%.*s\"", asset, feature, name, int(size), got, int(size), reinterpret_cast<const char*>(block.data() + at + offset));
  }

  void Surface(const garden::gardenFeature_Surface_Structure_s& surface) {
    Int("tag", 8, surface.tag);
    Float("rasterStep", 12, surface.rasterStep);
    Int("numVertices", kCountAt, surface.area.count);
    for (uint32_t v = 0; v < native::cursor::kCursorAreaMaxVertices; ++v) {
      const native::cursor::cursorAreaVertex_s& vertex = surface.area.vertices[v];
      const uint32_t point = kAreaAt + kPointBytes * v;
      Vec("area vertex pos", point, vertex.pos);
      Float("area vertex yaw", point + 12, vertex.yaw);
      Int("area vertex spade", point + 16, vertex.spade.get() == nullptr ? 0 : -1);
    }
    Int("area showsSpades", kCountAt + 4, surface.area.showsSpades);
    Int("area cursor", kCountAt + 8, surface.area.cursor.get() == nullptr ? 0 : -1);
    Int("area target", kCountAt + 12, surface.area.target.get() == nullptr ? 0 : -1);
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: gardenfeature_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("gardenfeature") == 0) {
    std::printf("gardenfeature_check: skipped (no pack under %s or no gardenfeature assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t features = 0, values = 0;
  uint64_t types[4] = {};
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "gardenfeature") continue;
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
    if (!native::assets::kLoaderGardenfeature.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const garden::gardenFeatureAsset_s*>(loaded.data);
    const int before = failures.Count();
    Compare compare{*block, failures, asset};
    size_t place = 0;
    // Stage 1's walk: by sizeOf until a feature whose opCodeEnum is 0.
    while (compare.at + 8 <= block->size() && compare.Word(4) != 0 && place < kMaxFeatures) {
      const uint32_t size = compare.Word(0);
      const uint32_t type = compare.Word(4);
      compare.feature = place;
      if (place >= record.features.size()) {
        failures.Fail("%s: the pack has a feature %zu (opCodeEnum %u) the record lacks", asset, place, type);
        break;
      }
      const garden::gardenFeature_s& feature = record.features[place];
      compare.Int("opCodeEnum", 4, static_cast<int32_t>(feature.head.common.opCodeEnum));
      if (compare.at + size > block->size() || size == 0) {
        failures.Fail("%s: feature %zu runs past the asset", asset, place);
        break;
      }
      if (static_cast<uint32_t>(feature.head.common.opCodeEnum) == type) {
        switch (feature.head.common.opCodeEnum) {
          case garden::gardenFeatureType_e::gardenFeature_Surface:
            compare.Surface(feature.surface);
            break;
          case garden::gardenFeatureType_e::gardenFeature_Tag:
            compare.Int("tag", 8, feature.tag.tag);
            compare.Vec("pos", 12, feature.tag.pos);
            compare.Rot("pyr", 24, feature.tag.pyr);
            break;
          case garden::gardenFeatureType_e::gardenFeature_TagGroup:
            compare.Text("tagGroupAid", 8, feature.tagGroup.tagGroupAid, garden::kGardenFeatureAidTextSize);
            compare.Vec("pos", 136, feature.tagGroup.pos);
            compare.Rot("pyr", 148, feature.tagGroup.pyr);
            compare.Int("onlyAddTagsNotAlreadyPresent", 160, feature.tagGroup.onlyAddTagsNotAlreadyPresent);
            break;
          default:
            failures.Fail("%s: feature %zu has opCodeEnum %d, which no reader reads", asset, place, static_cast<int32_t>(feature.head.common.opCodeEnum));
            break;
        }
        if (type < 4) ++types[type];
      }
      compare.at += size;
      ++place;
    }
    if (place != record.features.size()) failures.Fail("%s: the record has %zu features, the pack %zu before its end", asset, record.features.size(), place);
    features += place;
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("gardenfeature_check: %u of %u gardenfeature assets the same as the pack, %llu features (Surface %llu, Tag %llu, TagGroup %llu), %llu values compared\n", same, assets, static_cast<unsigned long long>(features),
              static_cast<unsigned long long>(types[1]), static_cast<unsigned long long>(types[2]), static_cast<unsigned long long>(types[3]), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("gardenfeature_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
