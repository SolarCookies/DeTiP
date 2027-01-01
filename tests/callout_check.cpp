// callout_check: the installed callout assets, as the callout loader gives them to the game (the native records
// db::dbCallout_s, game/db/db_types.h), against what stage 1 reads from the game's own pack (docs/native_install.md
// 10.4, Callout; the converter is install/converters/callout.cpp, the loader assets/loaders/callout.cpp).
//
// Stage 1 reads an open callout asset in place: a record at the asset's start, its type the half word at +2, the next
// record its type's size further on (g_dbCalloutRecordSizes, 0x82BF542C), up to the Null record, whose aid at +72 the
// type's init opens. For every callout asset of the install's index.csv this reads the asset from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, walks its records so,
// loads content/callout/<name>.json through the loader, and compares record by record: the type, chainToParent,
// avCalloutId and each field of the type at the offset stage 1's readers read it (avatarCalloutExecOnce, meExecSfx,
// avatarCalloutExecRumble, the trail's and the mate game's callbacks, dbCalloutAsset_meInitAsset), and that the Null
// record ends the asset, as it ends the record block.
//
// Usage: callout_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no callout assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "game/db/db_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderCallout;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace db = detip::native::db;

constexpr int kSkipped = 77;

// The retail record size of each type (g_dbCalloutRecordSizes), as stage 1 steps.
constexpr uint32_t kRecordSizes[db::kCalloutTypeCount] = {88, 216, 200, 80, 96, 88, 96, 88, 80, 80, 200};

uint32_t BigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
uint16_t BigU16(const uint8_t* p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }

// One asset's comparison.
class Compare {
 public:
  Compare(const char* asset, tests::Failures& failures) : asset_(asset), failures_(failures) {}

  void Word(const char* where, const char* what, uint32_t pack, uint32_t record) {
    ++values_;
    if (pack != record) failures_.Fail("%s %s %s: pack %u, record %u", asset_, where, what, pack, record);
  }
  void Float(const char* where, const char* what, uint32_t pack, float record) {
    ++values_;
    if (pack != std::bit_cast<uint32_t>(record)) failures_.Fail("%s %s %s: pack %.9g, record %.9g", asset_, where, what, std::bit_cast<float>(pack), record);
  }
  void Aid(const char* where, const char* what, const uint8_t* pack, const uint8_t* record) {
    ++values_;
    if (std::memcmp(pack, record, 8) != 0) failures_.Fail("%s %s %s: the aids differ", asset_, where, what);
  }
  void Text(const char* where, const char* what, const uint8_t* pack, const char* record, size_t bytes) {
    ++values_;
    if (std::memcmp(pack, record, bytes) != 0) failures_.Fail("%s %s %s: pack \"%.*s\", record \"%.*s\"", asset_, where, what, static_cast<int>(bytes), reinterpret_cast<const char*>(pack), static_cast<int>(bytes), record);
  }

  // A record's type's fields at their retail offsets.
  void Extra(const char* where, const uint8_t* p, const db::dbCallout_s& r) {
    const auto& e = r.extra;
    switch (r.common.calloutDb) {
      case db::kCalloutNull: Aid(where, "aidCalloutLink", p + 72, e.null.aidCalloutLink); break;
      case db::kCalloutSfxParticle:
        Text(where, "audioCue", p + 72, e.sfxParticle.audioCue, db::kCalloutCueSize);
        Word(where, "avSfxChannel", BigU32(p + 200), static_cast<uint32_t>(e.sfxParticle.avSfxChannel));
        Aid(where, "aidOpCodeParticle", p + 208, e.sfxParticle.aidOpCodeParticle);
        break;
      case db::kCalloutSfxOnly:
        Word(where, "channel", BigU32(p + 72), static_cast<uint32_t>(e.sfxOnly.channel));
        Text(where, "audioCue", p + 76, e.sfxOnly.audioCue, sizeof(e.sfxOnly.audioCue));
        break;
      case db::kCalloutParticleOnly: Aid(where, "aidOpCodeParticle", p + 72, e.particleOnly.aidOpCodeParticle); break;
      case db::kCalloutAttachedEmitter:
        Aid(where, "emitterAid", p + 72, e.attachedEmitter.emitterAid);
        Word(where, "attachToJoint", BigU32(p + 80), static_cast<uint32_t>(e.attachedEmitter.attachToJoint));
        Word(where, "jointRef", BigU32(p + 84), static_cast<uint32_t>(e.attachedEmitter.jointRef));
        Word(where, "flags", BigU32(p + 88), e.attachedEmitter.flags);
        Float(where, "scale", BigU32(p + 92), e.attachedEmitter.scale);
        break;
      case db::kCalloutAttachedEmitterLocator:
        Aid(where, "emitterAid", p + 72, e.attachedEmitterLocator.emitterAid);
        Word(where, "locatorId", BigU32(p + 80), static_cast<uint32_t>(e.attachedEmitterLocator.locatorId));
        Word(where, "flags", BigU32(p + 84), e.attachedEmitterLocator.flags);
        break;
      case db::kCalloutAttachedEmitterVolumes:
        Aid(where, "emitterAid", p + 72, e.attachedEmitterVolumes.emitterAid);
        Word(where, "useAllVolumes", BigU32(p + 80), static_cast<uint32_t>(e.attachedEmitterVolumes.useAllVolumes));
        Word(where, "volMask", BigU32(p + 84), e.attachedEmitterVolumes.volMask);
        Word(where, "flags", BigU32(p + 88), e.attachedEmitterVolumes.flags);
        break;
      case db::kCalloutRumble:
        Aid(where, "rumbleAid", p + 72, e.rumble.rumbleAid);
        Word(where, "privateFlag", BigU32(p + 80), static_cast<uint32_t>(e.rumble.privateFlag));
        break;
      case db::kCalloutFxCustom: Aid(where, "fxcustomAid", p + 72, e.fxCustom.fxcustomAid); break;
      case db::kCalloutCamShake: Aid(where, "camShakeAid", p + 72, e.camShake.camShakeAid); break;
      case db::kCalloutOneShotTune: Text(where, "audioCue", p + 72, e.oneShotTune.audioCue, db::kCalloutCueSize); break;
      default: break;
    }
  }

  uint64_t Values() const { return values_; }

 private:
  const char* asset_;
  tests::Failures& failures_;
  uint64_t values_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: callout_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("callout") == 0) {
    std::printf("callout_check: skipped (no pack under %s or no callout assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0;
  uint64_t records = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "callout") continue;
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
    if (!native::assets::kLoaderCallout.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto* const list = static_cast<const db::dbCallout_s*>(loaded.data);
    const size_t count = loaded.dataSize / sizeof(db::dbCallout_s);
    Compare compare(asset, failures);
    uint32_t at = 0;
    size_t i = 0;
    // Stage 1's walk: a record, then the next its type's size on, up to the Null record.
    for (;; ++i) {
      if (at + 4 > block->size()) {
        failures.Fail("%s: the pack's records run out at +%u without a Null record", asset, at);
        break;
      }
      const uint8_t* const p = block->data() + at;
      const uint16_t type = BigU16(p + 2);
      if (type >= db::kCalloutTypeCount || at + kRecordSizes[type] > block->size()) {
        failures.Fail("%s: the pack's record at +%u has type %u", asset, at, type);
        break;
      }
      if (i >= count) {
        failures.Fail("%s: the pack has more records than the record's %zu", asset, count);
        break;
      }
      const db::dbCallout_s& record = list[i];
      const std::string where = "record " + std::to_string(i);
      compare.Word(where.c_str(), "calloutDb", type, record.common.calloutDb);
      compare.Word(where.c_str(), "chainToParent", BigU16(p), record.common.chainToParent);
      compare.Text(where.c_str(), "avCalloutId", p + 4, record.common.avCalloutId, db::kCalloutIdSize);
      if (type == record.common.calloutDb) compare.Extra(where.c_str(), p, record);
      ++records;
      at += kRecordSizes[type];
      if (type == db::kCalloutNull) {
        if (i + 1 != count) failures.Fail("%s: the pack's Null record is record %zu, the record's last is %zu", asset, i, count - 1);
        if (at != block->size()) failures.Fail("%s: the pack's Null record ends at +%u, before the asset's end", asset, at);
        if (list[count - 1].calloutLink != nullptr) failures.Fail("%s: the loader filled the link the type's init fills", asset);
        break;
      }
    }
    values += compare.Values();
    if (loaded.release != nullptr) {
      loaded.release(loaded.data);
    } else {
      native::Free(loaded.data);
    }
  }
  std::printf("callout_check: %u assets, %llu records, %llu values compared\n", assets, static_cast<unsigned long long>(records), static_cast<unsigned long long>(values));
  std::printf("callout_check: %d failed\n", failures.Count());
  return failures.Count() == 0 ? 0 : 1;
}
