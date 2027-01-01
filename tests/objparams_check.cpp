// objparams_check: the installed object parameters assets, as the objparams loader gives them to the game (the native
// params structs of each class, laid out as the classes' meGetSize lay them out), against what stage 1 reads from the
// game's own pack (docs/native_install.md 10.4, Objparams; the converter is install/converters/objparams.cpp,
// the loader assets/loaders/objparams.cpp, the member tables assets/loaders/objparams/).
//
// Stage 1 reads an objparams asset in place (objParamsAssetOpenDuplicate copies it; each class's construct reads its
// fields at their offsets). So for every objparams asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, takes its kind from the
// pack (its classId, or the named assets' table), loads content/objparams/<name>.json through the loader, and compares
// the record with the pack member by member: each part where its kind places it natively and in the asset, every member
// at the offset stage 1 reads it (numbers by their bits, text up to its NUL with the rest zero, aids by their eight
// bytes, the size the native record's), and the bytes the game sets and the padding zero in the pack and the record.
//
// It also holds places stage 1's construct functions read (kStage1Reads, from the stage 1 code named there) against the
// members the native constructs read there: a member placed elsewhere than stage 1 reads it fails here.
//
// Usage: objparams_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no objparams assets.

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/objparams/objparams_members.h"
#include "core/native_alloc.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderObjparams;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace objparams = detip::native::assets::objparams;
namespace tests = detip::tests;

constexpr int kSkipped = 77;

// objParams_s.classId: "objDefId_" and the class's name, 64 characters at +74.
constexpr uint32_t kClassIdOffset = 74;
constexpr uint32_t kClassIdSize = 64;

// A place a stage 1 construct reads a class's parameters at (the whole asset's offset), and the member the native
// construct reads there ("<part>.<path>").
struct Stage1Read {
  std::string_view kind;
  uint32_t offset;
  std::string_view member;
};

constexpr std::string_view kTune = "entitySceneControlPinataAmbientTune";

constexpr Stage1Read kStage1Reads[] = {
    // The ambient tune controller (stage 1 entity_scenecontrol_pinata_ambienttune.cpp: meLoadAmbienceCuelists opens the
    // cue lists at these offsets; the construct reads the volumes, times and fades).
    {kTune, 208, "entitySceneControlPinataAmbientTune.mainGarden.dayTunes"},
    {kTune, 336, "entitySceneControlPinataAmbientTune.mainGarden.nightTunes"},
    {kTune, 464, "entitySceneControlPinataAmbientTune.mainGarden.dayAmbience"},
    {kTune, 592, "entitySceneControlPinataAmbientTune.mainGarden.nightAmbience"},
    {kTune, 720, "entitySceneControlPinataAmbientTune.subGardens[0].dayTunes"},
    {kTune, 976, "entitySceneControlPinataAmbientTune.subGardens[0].dayAmbience"},
    {kTune, 1232, "entitySceneControlPinataAmbientTune.subGardens[1].dayTunes"},
    {kTune, 1616, "entitySceneControlPinataAmbientTune.subGardens[1].nightAmbience"},
    {kTune, 1744, "entitySceneControlPinataAmbientTune.creditsDayTunes"},
    {kTune, 1872, "entitySceneControlPinataAmbientTune.creditsNightTunes"},
    {kTune, 2000, "entitySceneControlPinataAmbientTune.mainTuneVolume"},
    {kTune, 2004, "entitySceneControlPinataAmbientTune.flirtTuneVolume"},
    {kTune, 2008, "entitySceneControlPinataAmbientTune.fightTuneVolume"},
    {kTune, 2012, "entitySceneControlPinataAmbientTune.ambientVolume"},
    {kTune, 2016, "entitySceneControlPinataAmbientTune.dawnStart"},
    {kTune, 2028, "entitySceneControlPinataAmbientTune.duskEnd"},
    {kTune, 2032, "entitySceneControlPinataAmbientTune.fadeOutLength"},
    {kTune, 2036, "entitySceneControlPinataAmbientTune.minDelay"},
    {kTune, 2040, "entitySceneControlPinataAmbientTune.maxDelay"},
    {kTune, 2044, "entitySceneControlPinataAmbientTune.requiredTimeRemainingTune"},
    {kTune, 2048, "entitySceneControlPinataAmbientTune.requiredTimeRemainingAmbient"},
    {kTune, 2052, "entitySceneControlPinataAmbientTune.fightTunes"},
    {kTune, 2184, "entitySceneControlPinataAmbientTune.fightFades"},
    {kTune, 2200, "entitySceneControlPinataAmbientTune.flirtTunes"},
    {kTune, 2332, "entitySceneControlPinataAmbientTune.flirtFades"},
    {kTune, 2348, "entitySceneControlPinataAmbientTune.modeCues[0].cue"},
    // The challenges controller (sub_823AB7F0 opens its settings by name at +208).
    {"entitySceneControlPinataChallenges", 208, "entitySceneControlPinataChallenges.settingsAid"},
    // The bag (stage 1 entity_avatar_pinata_bag.cpp: kParamsHeight to kParamsTexture).
    {"entityAvatarPinataBag", 616, "entityAvatarPinataBag.displayHeight"},
    {"entityAvatarPinataBag", 620, "entityAvatarPinataBag.fertiliseRadius"},
    {"entityAvatarPinataBag", 624, "entityAvatarPinataBag.animSpeed"},
    {"entityAvatarPinataBag", 632, "entityAvatarPinataBag.fx"},
    {"entityAvatarPinataBag", 640, "entityAvatarPinataBag.texture"},
    // The toy (stage 1 entity_avatar_pinata_trap.cpp: the squash effect's asset at +616).
    {"entityAvatarPinataToy", 616, "entityAvatarPinataToy.squashAsset"},
    // Every object's own parameters (objParams_s): its size, tag and class.
    {"*", 8, "size"},
    {"*", 10, "tag"},
    {"*", 74, "classId"},
};

uint64_t PackNumber(const uint8_t* at, uint32_t width) {
  uint64_t value = 0;
  for (uint32_t i = 0; i < width; ++i) {
    value = (value << 8) | at[i];
  }
  return value;
}

uint64_t RecordNumber(const uint8_t* at, uint32_t width) {
  uint64_t value = 0;
  std::memcpy(&value, at, width);
  return value;
}

bool AllZero(const uint8_t* at, size_t bytes) {
  return std::all_of(at, at + bytes, [](uint8_t b) { return b == 0; });
}

// Every member of a kind's parts against the pack.
class Compare {
 public:
  Compare(tests::Failures& failures, const std::string& asset, const std::vector<uint8_t>& block, const uint8_t* record, size_t recordSize) : failures_(failures), asset_(asset), block_(block), record_(record), recordSize_(recordSize) {}

  uint32_t members() const { return members_; }
  const std::map<std::string, uint32_t>& places() const { return places_; }

  void Part(const objparams::Placed& placed) {
    const objparams::Part& part = *placed.part;
    for (const objparams::Member& member : part.members) {
      const std::string path = std::string(part.JsonName()) + "." + std::string(member.path);
      const uint32_t guest = placed.guest + member.guest;
      places_[path] = guest;
      // The objParams_s members every kind starts with, by their name alone (the "*" reads).
      if (placed.guest == 0 && (guest == 8 || guest == 10 || guest == 74)) {
        const std::string last = path.substr(path.rfind('.') + 1);
        if (last == "size" || last == "tag" || last == "classId") {
          places_.emplace(last, guest);
        }
      }
      ++members_;
      const uint32_t width = objparams::Width(member.scalar);
      const size_t bytes = size_t(width) * member.count;
      if (guest + bytes > block_.size() || placed.offset + member.offset + bytes > recordSize_) {
        failures_.Fail("%s: %s lies past the asset's or the record's end (+%u)", asset_.c_str(), path.c_str(), guest);
        continue;
      }
      const uint8_t* pack = block_.data() + guest;
      const uint8_t* mine = record_ + placed.offset + member.offset;
      switch (member.scalar) {
        case objparams::Scalar::kSize:
          if (PackNumber(pack, 2) != block_.size() || RecordNumber(mine, 2) != recordSize_) {
            failures_.Fail("%s: %s is %llu (the pack's %llu), not the record's size %zu", asset_.c_str(), path.c_str(), static_cast<unsigned long long>(RecordNumber(mine, 2)), static_cast<unsigned long long>(PackNumber(pack, 2)), recordSize_);
          }
          continue;
        case objparams::Scalar::kRuntime:
        case objparams::Scalar::kZero:
          if (!AllZero(pack, bytes) || !AllZero(mine, bytes)) {
            failures_.Fail("%s: %s is not zero in the pack or the record", asset_.c_str(), path.c_str());
          }
          continue;
        case objparams::Scalar::kChar: {
          const size_t length = strnlen(reinterpret_cast<const char*>(pack), member.count);
          if (std::memcmp(pack, mine, member.count) != 0) {
            failures_.Fail("%s: %s is \"%.*s\", the pack's \"%.*s\"", asset_.c_str(), path.c_str(), int(member.count), reinterpret_cast<const char*>(mine), int(length), reinterpret_cast<const char*>(pack));
          }
          continue;
        }
        case objparams::Scalar::kAid:
        case objparams::Scalar::kHex:
          // An aid is kept as the pack's eight bytes (the top byte first); bytes the struct does not name as they are.
          if (std::memcmp(pack, mine, bytes) != 0) {
            failures_.Fail("%s: %s differs from the pack's bytes (+%u)", asset_.c_str(), path.c_str(), guest);
          }
          continue;
        default: break;
      }
      for (uint32_t i = 0; i < member.count; ++i) {
        const uint64_t expected = PackNumber(pack + i * width, width);
        const uint64_t got = RecordNumber(mine + i * width, width);
        if (expected != got) {
          failures_.Fail("%s: %s[%u] is %llx, the pack's %llx (+%u)", asset_.c_str(), path.c_str(), i, static_cast<unsigned long long>(got), static_cast<unsigned long long>(expected), guest);
        }
      }
    }
  }

 private:
  tests::Failures& failures_;
  const std::string& asset_;
  const std::vector<uint8_t>& block_;
  const uint8_t* record_;
  size_t recordSize_;
  uint32_t members_ = 0;
  std::map<std::string, uint32_t> places_;
};

// The kind of an asset as the pack has it: the named assets' table, else its classId.
std::string KindOf(const std::string& name, const std::vector<uint8_t>& block) {
  for (const objparams::Named& named : objparams::NamedAssets()) {
    if (named.asset == name) return std::string(named.kind);
  }
  if (block.size() < kClassIdOffset + kClassIdSize) return {};
  const auto* text = reinterpret_cast<const char*>(block.data() + kClassIdOffset);
  std::string classId(text, std::find(text, text + kClassIdSize, '\0'));
  constexpr std::string_view kPrefix = "objDefId_";
  return classId.rfind(kPrefix, 0) == 0 ? classId.substr(kPrefix.size()) : classId;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: objparams_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("objparams") == 0) {
    std::printf("objparams_check: skipped (no pack under %s or no objparams assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }
  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t members = 0, bytes = 0, recordBytes = 0;
  std::map<std::string, uint32_t> kinds;
  std::map<std::string, std::map<std::string, uint32_t>> places;  // the members' places by kind
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "objparams") continue;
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
    const std::string kindName = KindOf(row.name, *block);
    const objparams::Kind* kind = objparams::FindKind(kindName);
    if (kind == nullptr) {
      failures.Fail("%s: no record is of its class \"%s\"", row.name.c_str(), kindName.c_str());
      continue;
    }
    objparams::Placed placed[objparams::kMaxParts];
    size_t parts = 0;
    uint32_t guestSize = 0;
    const size_t size = objparams::Place(*kind, placed, &parts, &guestSize);
    if (guestSize != block->size()) {
      failures.Fail("%s: its class \"%s\" lays out %u bytes on the console, the asset is %zu", row.name.c_str(), kindName.c_str(), guestSize, block->size());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderObjparams.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const int before = failures.Count();
    if (loaded.dataSize != size) {
      failures.Fail("%s: the loader gave %u bytes, the class \"%s\" lays out %zu", row.name.c_str(), loaded.dataSize, kindName.c_str(), size);
    } else {
      Compare compare(failures, row.name, *block, static_cast<const uint8_t*>(loaded.data), size);
      for (size_t p = 0; p < parts; ++p) compare.Part(placed[p]);
      members += compare.members();
      places.emplace(kindName, compare.places());
    }
    bytes += block->size();
    recordBytes += loaded.dataSize;
    ++kinds[kindName];
    if (failures.Count() == before) ++same;
    native::Free(loaded.data);  // one block from the native allocator (the loader gives no release)
  }
  // Every place stage 1 reads, at the member the native constructs read there.
  uint32_t reads = 0;
  for (const Stage1Read& read : kStage1Reads) {
    bool any = false;
    for (const auto& [kind, members] : places) {
      if (read.kind != "*" && read.kind != kind) continue;
      any = true;
      ++reads;
      const auto found = members.find(std::string(read.member));
      if (found == members.end()) {
        failures.Fail("stage 1 reads %s +%u, which the record has no member %s for", kind.c_str(), read.offset, std::string(read.member).c_str());
      } else if (found->second != read.offset) {
        failures.Fail("stage 1 reads %s +%u as %s, which the record holds from +%u", kind.c_str(), read.offset, std::string(read.member).c_str(), found->second);
      }
    }
    if (!any) failures.Fail("stage 1 reads %s +%u, a class no asset is of", std::string(read.kind).c_str(), read.offset);
  }
  std::printf("objparams: %u assets of %zu classes, %u the same as the pack member by member, %llu members compared (%llu bytes of assets, %llu bytes of native records)\n", assets, kinds.size(), same, static_cast<unsigned long long>(members), static_cast<unsigned long long>(bytes), static_cast<unsigned long long>(recordBytes));
  std::printf("  places stage 1 reads, held against the members read there: %u\n", reads);
  if (failures.Count() > 0) {
    std::printf("objparams_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("objparams_check: all match\n");
  return 0;
}
