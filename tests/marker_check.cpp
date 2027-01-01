// marker_check: the installed markers assets, as the marker loader gives them to the game (the native record, an array
// of marker::marker_s ended by the type 0 marker, game/marker/marker_types.h), against what stage 1 reads from the
// game's own pack (docs/native_install.md 10, Adding an asset type; the converter is install/converters/
// marker.cpp, the loader assets/loaders/marker.cpp).
//
// Stage 1 reads a markers asset in place: markerListAlloc (0x82241740) copies its markers, stepping by each type's
// length in the marker size table (0x82117420) up to the type 0 marker, and its readers read each marker's fields at
// fixed offsets. So for every marker asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, steps through it as
// markerListAlloc does, loads content/marker/<name>.json through the loader, and compares marker by marker and field by
// field:
//
// * the same number of markers, the record's last one the type 0 marker, the pack's list ending exactly at its end;
// * each marker's type;
// * the common part and each field the native readers read against the pack's value at the offset stage 1's readers
//   read it (written here from stage 1's markerAvatarExecute, markerObjExecute, the region, sound source and place tag
//   handlers, the pinata markers code, the garden's way points and features, the race and the show, not from the
//   converter's layouts): words and floats by their bits, half words and bytes, aids by their eight bytes, names as
//   text;
// * every byte of a marker no field is read from zero in the pack, so the record leaves out nothing the asset holds.
//
// Usage: marker_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no marker assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "game/marker/marker_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderMarker;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace mk = detip::native::marker;

constexpr int kSkipped = 77;

// The bytes of each marker (the marker size table at 0x82117420), by which markerListAlloc steps.
constexpr uint32_t kMarkerSizes[mk::kMarkerTypeModAvatar] = {
    48, 48, 56, 88, 96, 128, 48, 136, 112, 48, 64, 48, 144, 56, 56, 48, 48, 64, 56, 120, 120, 64, 48, 64,
    96, 56, 80, 48, 88, 64, 96, 48, 56, 48, 48, 48, 48, 48, 64, 64, 48, 48, 48, 48, 48, 96, 96,
};

// One marker of the pack held against its record: each field compared with the pack's bytes at stage 1's offset, the
// bytes compared remembered so the rest can be checked to be zero.
class MarkerCheck {
 public:
  MarkerCheck(tests::Failures& failures, const std::string& asset, size_t index, const uint8_t* marker, uint32_t size) : failures_(failures), asset_(asset), index_(index), marker_(marker), covered_(size, false) {
    Cover(0, 2);  // the type half word
  }

  void Word(const char* name, uint32_t offset, uint32_t value) {
    Cover(offset, 4);
    const uint32_t pack = detip::install::LoadBigU32(marker_ + offset);
    ++values_;
    if (pack != value) {
      failures_.Fail("%s: marker %zu %s (+%u) is %u, the pack's %u", asset_.c_str(), index_, name, offset, value, pack);
    }
  }
  void Word(const char* name, uint32_t offset, int32_t value) { Word(name, offset, static_cast<uint32_t>(value)); }
  void Float(const char* name, uint32_t offset, float value) { Word(name, offset, std::bit_cast<uint32_t>(value)); }
  void Rot(const char* name, uint32_t offset, const native::ml::mlRot_s& value) {
    Float(name, offset, value.p);
    Float(name, offset + 4, value.y);
    Float(name, offset + 8, value.r);
  }

  void Half(const char* name, uint32_t offset, uint32_t value) {
    Cover(offset, 2);
    const uint32_t pack = (uint32_t(marker_[offset]) << 8) | marker_[offset + 1];
    ++values_;
    if (pack != value) {
      failures_.Fail("%s: marker %zu %s (+%u) is %u, the pack's %u", asset_.c_str(), index_, name, offset, value, pack);
    }
  }

  void Byte(const char* name, uint32_t offset, uint8_t value) {
    Cover(offset, 1);
    ++values_;
    if (marker_[offset] != value) {
      failures_.Fail("%s: marker %zu %s (+%u) is %u, the pack's %u", asset_.c_str(), index_, name, offset, value, marker_[offset]);
    }
  }

  void Vec(const char* name, uint32_t offset, const native::ml::mlVec& value) {
    Float(name, offset, value.x);
    Float(name, offset + 4, value.y);
    Float(name, offset + 8, value.z);
  }

  void Floats(const char* name, uint32_t offset, const float* values, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
      Float(name, offset + 4 * i, values[i]);
    }
  }

  void Aid(const char* name, uint32_t offset, const uint8_t* value) {
    Cover(offset, 8);
    ++values_;
    if (std::memcmp(marker_ + offset, value, 8) != 0) {
      failures_.Fail("%s: marker %zu %s (+%u) is %016llx, the pack's %016llx", asset_.c_str(), index_, name, offset, static_cast<unsigned long long>(tests::AidOf(value)), static_cast<unsigned long long>(tests::AidOf(marker_ + offset)));
    }
  }

  void Text(const char* name, uint32_t offset, const char* value, uint32_t room) {
    Cover(offset, room);
    ++values_;
    if (std::memcmp(marker_ + offset, value, room) != 0) {
      failures_.Fail("%s: marker %zu %s (+%u) is \"%.*s\", the pack's \"%.*s\"", asset_.c_str(), index_, name, offset, static_cast<int>(room), value, static_cast<int>(room), reinterpret_cast<const char*>(marker_ + offset));
    }
  }

  // Every byte no operand was read from must be zero in the pack.
  void Rest() {
    for (size_t i = 0; i < covered_.size(); ++i) {
      if (!covered_[i] && marker_[i] != 0) {
        failures_.Fail("%s: marker %zu has byte +%zu (%02x) the record does not hold", asset_.c_str(), index_, i, marker_[i]);
      }
    }
  }

  uint32_t Values() const { return values_; }

 private:
  void Cover(uint32_t offset, uint32_t bytes) {
    for (uint32_t i = 0; i < bytes && offset + i < covered_.size(); ++i) {
      covered_[offset + i] = true;
    }
  }

  tests::Failures& failures_;
  const std::string& asset_;
  size_t index_;
  const uint8_t* marker_;
  std::vector<bool> covered_;
  uint32_t values_ = 0;
};

// An avatar marker's fields (markerAvatarExecute: the three aids from +48, the model override +72 and the two flags).
void CheckAvatar(MarkerCheck& c, const mk::marker_Avatar_Structure_s& x) {
  c.Aid("modelAid", 48, x.modelAid);
  c.Aid("animAid", 56, x.animAid);
  c.Aid("animEventsAid", 64, x.animEventsAid);
  c.Word("modelOverride", 72, x.modelOverride);
  c.Word("alwaysVisible", 76, x.alwaysVisible);
  c.Word("dontAnimateWhenCulled", 80, x.dontAnimateWhenCulled);
}

// A marker's common part and its type's fields, at the offsets stage 1's readers read them.
void CheckFields(MarkerCheck& c, const mk::marker_s& m) {
  const mk::marker_Common_Structure_s& common = m.common;
  c.Half("uniqueId", 2, common.uniqueId);
  c.Half("childId", 4, common.childId);
  c.Vec("pos", 8, common.pos);
  c.Float("pyr.p", 20, common.pyr.p);
  c.Float("pyr.y", 24, common.pyr.y);
  c.Float("pyr.r", 28, common.pyr.r);
  c.Float("scale", 32, common.scale);
  c.Word("onlyCreateOnHost", 36, common.onlyCreateOnHost);
  c.Word("createLocalInNetGame", 40, common.createLocalInNetGame);
  switch (common.markerId) {
    case 3:
      CheckAvatar(c, m.avatar);
      break;
    case 6:  // the cue hash +44
      c.Word("cue", 44, m.soundSource.cue.hash);
      break;
    case 7:
      c.Byte("regionId", 44, m.region.regionId);
      c.Byte("flags", 45, m.region.flags);
      c.Float("radius", 48, m.region.radius);
      c.Text("tag", 52, m.region.tag, mk::kRegionTagSize);
      c.Word("cameraMode", 116, m.region.cameraMode);
      c.Word("distance", 120, m.region.distance);
      c.Word("pivot", 124, m.region.pivot);
      c.Word("alert", 128, m.region.alert);
      break;
    case 8:  // markerObjExecute: the two aids, then the object's values from +64
      c.Aid("aid", 48, m.emitter.aid);
      c.Aid("secondAid", 56, m.emitter.secondAid);
      c.Floats("unknown40", 64, m.emitter.unknown_40, 3);
      c.Float("unknown4C", 76, m.emitter.unknown_4C);
      c.Word("unknown50", 80, m.emitter.unknown_50);
      c.Floats("unknown54", 84, m.emitter.unknown_54, 4);
      c.Floats("unknown64", 100, m.emitter.unknown_64, 3);
      break;
    case 11:
      c.Word("id", 44, m.cameraStart.id);
      break;
    case 12:
      c.Byte("regionId", 44, m.regionBox.regionId);
      c.Byte("flags", 45, m.regionBox.flags);
      c.Float("radiusX", 48, m.regionBox.radiusX);
      c.Float("radiusY", 52, m.regionBox.radiusY);
      c.Float("radiusZ", 56, m.regionBox.radiusZ);
      c.Text("tag", 60, m.regionBox.tag, mk::kRegionTagSize);
      c.Word("cameraMode", 124, m.regionBox.cameraMode);
      c.Word("distance", 128, m.regionBox.distance);
      c.Word("pivot", 132, m.regionBox.pivot);
      c.Word("alert", 136, m.regionBox.alert);
      break;
    case 13:
      c.Aid("aid", 48, m.avatarParams.aid);
      break;
    case 14:
      c.Float("height", 44, m.fakeTarget.height);
      c.Float("radius", 48, m.fakeTarget.radius);
      break;
    case 19:
      c.Text("moveName", 44, m.cameraMoveTo.moveName, mk::kCameraMoveNameSize);
      c.Vec("posFocal", 108, m.cameraMoveTo.posFocal);
      break;
    case 21:  // the way points' hub: the spawn point +44, the kind +52, the entry type +56
      c.Half("spawnPoint", 44, m.pinataSpawn.spawnPoint);
      c.Float("unknown30", 48, m.pinataSpawn.unknown_30);
      c.Word("kind", 52, m.pinataSpawn.kind);
      c.Word("entryType", 56, m.pinataSpawn.entryType);
      break;
    case 25:  // mePlaceObjectAtMarker: the radius +44, the tag group +48
      c.Float("radius", 44, m.pinataPlaceObj.radius);
      c.Aid("groupAid", 48, m.pinataPlaceObj.groupAid);
      break;
    case 26:  // meAddCutsceneAnimal: the three aids from +48; the cutscene commands' +72
      c.Aid("modelAid", 48, m.cutsceneAnimal.modelAid);
      c.Aid("animAid", 56, m.cutsceneAnimal.animAid);
      c.Aid("animName", 64, m.cutsceneAnimal.animName);
      c.Word("cutsceneNum", 72, m.cutsceneAnimal.cutsceneNum);
      break;
    case 27:  // markerPinataPlaceTagExecute: the tag +44
    case 37:  // the garden's obstacles
      c.Word("tag", 44, m.pinataPlaceTag.tag);
      break;
    case 28:  // meAddBackgroundProp: the chance +44, the tags from +48
      c.Word("chance", 44, m.backgroundProp.chance);
      c.Word("tag1", 48, m.backgroundProp.tags[0]);
      c.Word("tag2", 52, m.backgroundProp.tags[1]);
      c.Word("tag3", 56, m.backgroundProp.tags[2]);
      break;
    case 31:  // supportPinataMarkerGetStartingPoint: the group byte +44
      c.Byte("group", 44, static_cast<uint8_t>(m.startingPos.group));
      break;
    case 32:
      c.Byte("playerIndex", 44, m.racePodium.playerIndex);
      c.Word("racePos", 48, m.racePodium.racePos);
      break;
    case 38:  // the garden feature controller: the feature +48, the snap +56
      c.Aid("aid", 48, m.gardenFeature.aid);
      c.Word("snap", 56, m.gardenFeature.snap);
      break;
    case 39:  // meAddContender: the effect's name +48, the rank +56
      c.Aid("nameAid", 48, m.showContender.nameAid);
      c.Word("rank", 56, m.showContender.rank);
      break;
    case 45:  // the race's helpers: an avatar marker and the helper's tag +88
      CheckAvatar(c, m.raceHelper.avatar);
      c.Word("helperTag", 88, m.raceHelper.helperTag);
      break;
    case 46:  // the show's crowd: an avatar marker and the competitor +88
      CheckAvatar(c, m.showCrowd.avatar);
      c.Word("competitor", 88, m.showCrowd.competitor);
      break;
    default:  // the types with no fields of their own
      break;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: marker_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("marker") == 0) {
    std::printf("marker_check: skipped (no pack under %s or no marker assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t markers = 0, values = 0, bytes = 0;
  std::map<uint32_t, uint64_t> counts;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "marker") continue;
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
    if (!native::assets::kLoaderMarker.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto* record = static_cast<const mk::marker_s*>(loaded.data);
    const size_t count = loaded.dataSize / sizeof(mk::marker_s);
    const int before = failures.Count();
    bytes += block->size();

    // The list stepped as markerListAlloc steps it, marker by marker beside the record's.
    size_t at = 0, n = 0;
    bool ended = false;
    while (!ended) {
      if (at + 2 > block->size()) {
        failures.Fail("%s: the pack's list has no type 0 marker", row.name.c_str());
        break;
      }
      const uint32_t type = (uint32_t(block->data()[at]) << 8) | block->data()[at + 1];
      if (type >= mk::kMarkerTypeModAvatar || at + kMarkerSizes[type] > block->size()) {
        failures.Fail("%s: the pack's marker %zu (+%zu) is of type %u, past the size table or the asset's end", row.name.c_str(), n, at, type);
        break;
      }
      if (n >= count) {
        failures.Fail("%s: the record has %zu markers, the pack more", row.name.c_str(), count);
        break;
      }
      const mk::marker_s& marker = record[n];
      if (marker.common.markerId != type) {
        failures.Fail("%s: marker %zu is of type %u, the pack's %u", row.name.c_str(), n, marker.common.markerId, type);
        break;
      }
      MarkerCheck check(failures, row.name, n, block->data() + at, kMarkerSizes[type]);
      CheckFields(check, marker);
      check.Rest();
      values += check.Values();
      ++counts[type];
      at += kMarkerSizes[type];
      ++n;
      ended = type == mk::kMarkerTypeEnd;
    }
    if (ended && at != block->size()) {
      failures.Fail("%s: the pack's list ends at +%zu, its asset at +%zu", row.name.c_str(), at, block->size());
    }
    if (ended && n != count) {
      failures.Fail("%s: the record has %zu markers, the pack %zu", row.name.c_str(), count, n);
    }
    markers += n;
    if (failures.Count() == before) ++same;
    native::Free(loaded.data);  // one block from the native allocator (the loader gives no release)
  }

  std::printf("marker: %u assets, %u the same as the pack marker by marker, %llu markers (the type 0 ones included), %llu fields compared, %llu bytes\n", assets, same, static_cast<unsigned long long>(markers), static_cast<unsigned long long>(values), static_cast<unsigned long long>(bytes));
  for (const auto& [type, n] : counts) std::printf("  %s: %llu\n", mk::kMarkerTypeNames[type], static_cast<unsigned long long>(n));
  if (failures.Count() > 0) {
    std::printf("marker_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("marker_check: all match\n");
  return 0;
}
