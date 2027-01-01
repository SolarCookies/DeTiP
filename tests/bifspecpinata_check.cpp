// bifspecpinata_check: the installed bif specs, as the bifspecpinata loader gives them to the game (the native record
// bif::dbBifSpecItem_s, game/bif/bif_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/bifspecpinata.cpp, the
// loader assets/loaders/bifspecpinata.cpp).
//
// Stage 1's spec parser (bifSpecInstCreateBifCollaboration, bifSpecGetPartCatalystGrowthStage, the bif journal and the
// produce collection) steps a spec's items in place: the itemEnum at +0, the step to the next (sizeOf) at +4, a Null
// item ending the run; each item handler reads its item's members at the retail offsets (meHandleItemBranch the
// branch's aids, joint, flags, stage, value and uid, the templates' anim settings, stunting, water drop emitter and
// times, meHandleItemHead the head's aid, joint, locators, five anim pairs, stage and switch, and so on). So for every
// bifspecpinata asset of the install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found
// through debug_hash.bin) with the installer's caff reader, steps it as stage 1 does beside the record's items stepped by
// dbBifSpecItemNext, and compares item by item and member by member (floats by their bits, aids by their 8 bytes).
// An item's own template is compared where the data holds it, its common part included (the template's kind).
//
// Usage: bifspecpinata_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1
// when anything differs, 77 (skipped, for ctest) when the game folder or the install has no bifspecpinata assets.

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "game/bif/bif_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderBifspecpinata;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace install = detip::install;
namespace bif = detip::native::bif;

constexpr int kSkipped = 77;
constexpr size_t kMaxItems = 4096;

// The pack's asset, and how a member is compared with it.
struct Compare {
  const std::vector<uint8_t>& block;
  tests::Failures& failures;
  const char* asset;
  size_t item = 0;
  size_t at = 0;  // the item's offset in the asset (or its own template's)
  uint64_t values = 0;

  uint32_t Word(uint32_t offset) const { return install::LoadBigU32(block.data() + at + offset); }
  uint16_t Half(uint32_t offset) const { return install::LoadBigU16(block.data() + at + offset); }

  void Int(const char* name, uint32_t offset, int32_t got) {
    ++values;
    const int32_t wanted = static_cast<int32_t>(Word(offset));
    if (got != wanted) failures.Fail("%s: item %zu %s is %d, the pack's %d", asset, item, name, got, wanted);
  }
  void Unsigned(const char* name, uint32_t offset, uint32_t got) {
    ++values;
    if (got != Word(offset)) failures.Fail("%s: item %zu %s is %u, the pack's %u", asset, item, name, got, Word(offset));
  }
  void Short(const char* name, uint32_t offset, int32_t got) {
    ++values;
    const int32_t wanted = static_cast<int16_t>(Half(offset));
    if (got != wanted) failures.Fail("%s: item %zu %s is %d, the pack's %d", asset, item, name, got, wanted);
  }
  void UShort(const char* name, uint32_t offset, uint32_t got) {
    ++values;
    if (got != Half(offset)) failures.Fail("%s: item %zu %s is %u, the pack's %u", asset, item, name, got, Half(offset));
  }
  void Float(const char* name, uint32_t offset, float got) {
    ++values;
    if (std::bit_cast<uint32_t>(got) != Word(offset)) failures.Fail("%s: item %zu %s is %.9g, the pack's %.9g", asset, item, name, got, std::bit_cast<float>(Word(offset)));
  }
  void Aid(const char* name, uint32_t offset, const uint8_t* got) {
    ++values;
    if (std::memcmp(got, block.data() + at + offset, bif::kAidSize) != 0) failures.Fail("%s: item %zu %s differs from the pack's aid", asset, item, name);
  }
  void Kind(const char* name, uint32_t offset, bif::dbBifSpecItem_e got) { Unsigned(name, offset, static_cast<uint32_t>(got)); }

  void AnimSettings(uint32_t base, const bif::dbBifSpec_AnimSettings_s& settings) {
    Float("animSettings.cycleDurationScale", base, settings.cycleDurationScale);
    Float("animSettings.cycleDurationVariation.x", base + 4, settings.cycleDurationVariation.x);
    Float("animSettings.cycleDurationVariation.y", base + 8, settings.cycleDurationVariation.y);
    Float("animSettings.spurtCycleDurationScale", base + 12, settings.spurtCycleDurationScale);
    Float("animSettings.fruitBranchCycleDurationScale", base + 16, settings.fruitBranchCycleDurationScale);
  }

  // The templates, from `base` (the template item's start, or its item's ownTemplate).
  void BranchTemplate(uint32_t base, const bif::dbBifSpecItem_BranchTemplate_Structure_s& t) {
    Kind("common.itemEnum", base, t.common.itemEnum);
    Float("stuntingProbability", base + 8, t.stuntingProbability);
    Float("minStuntCycle", base + 12, t.minStuntCycle);
    Int("stuntingImmunityDepth", base + 16, t.stuntingImmunityDepth);
    AnimSettings(base + 20, t.animSettings);
    Int("waterDropFx.useBudLocators", base + 40, t.waterDropFx.useBudLocators);
    Aid("waterDropFx.emitterFxAid", base + 48, t.waterDropFx.emitterFxAid);
    Float("waterDropFx.emitterRateMin", base + 56, t.waterDropFx.emitterRateMin);
    Float("waterDropFx.emitterRateMax", base + 60, t.waterDropFx.emitterRateMax);
    Float("extremityTickInterval", base + 64, t.extremityTickInterval);
    Int("startAnimsOnDemand", base + 68, t.startAnimsOnDemand);
  }
  void FruitPointTemplate(uint32_t base, const bif::dbBifSpecItem_FruitPointTemplate_Structure_s& t) {
    Kind("common.itemEnum", base, t.common.itemEnum);
    Int("typeDb", base + 8, t.typeDb);
    Float("immatureDuration", base + 12, t.immatureDuration);
    Float("immatureDurationVariation.x", base + 16, t.immatureDurationVariation.x);
    Float("immatureDurationVariation.y", base + 20, t.immatureDurationVariation.y);
    Float("productionTimeEach", base + 24, t.productionTimeEach);
    Float("pausedDuration", base + 28, t.pausedDuration);
    Float("pausedDurationVariation.x", base + 32, t.pausedDurationVariation.x);
    Float("pausedDurationVariation.y", base + 36, t.pausedDurationVariation.y);
  }
  void HeadTemplate(uint32_t base, const bif::dbBifSpecItem_HeadTemplate_Structure_s& t) {
    Kind("common.itemEnum", base, t.common.itemEnum);
    AnimSettings(base + 8, t.animSettings);
    Int("startAnimsOnDemand", base + 28, t.startAnimsOnDemand);
    Int("seedTypeDb", base + 32, t.seedTypeDb);
    Int("flowerHeadTypeDb", base + 36, t.flowerHeadTypeDb);
    Float("headStats.budOpenDuration", base + 40, t.headStats.budOpenDuration);
    Float("headStats.flowerOpenDelay", base + 44, t.headStats.flowerOpenDelay);
    Float("headStats.flowerClosedDelay", base + 48, t.headStats.flowerClosedDelay);
    Float("headStats.stateTimerVariation", base + 52, t.headStats.stateTimerVariation);
    Float("headStats.flowerClosedPeriod.start", base + 56, t.headStats.flowerClosedPeriod.start);
    Float("headStats.flowerClosedPeriod.finish", base + 60, t.headStats.flowerClosedPeriod.finish);
  }
  void VegBoostTemplate(uint32_t base, const bif::dbBifSpecItem_VegBoostTemplate_Structure_s& t) {
    Kind("common.itemEnum", base, t.common.itemEnum);
    AnimSettings(base + 8, t.animSettings);
    Int("startAnimsOnDemand", base + 28, t.startAnimsOnDemand);
  }
  void BudTemplate(uint32_t base, const bif::dbBifSpecItem_BudTemplate_Structure_s& t) {
    Kind("common.itemEnum", base, t.common.itemEnum);
    Int("avatarTagDb", base + 8, t.avatarTagDb);
    Float("animCycleDurationScale", base + 12, t.animCycleDurationScale);
  }
  void VegetableTemplate(uint32_t base, const bif::dbBifSpecItem_VegetableTemplate_Structure_s& t) {
    Kind("common.itemEnum", base, t.common.itemEnum);
    Int("typeDb", base + 8, t.typeDb);
  }

  // One item's members where its handler reads them.
  void Item(const bif::dbBifSpecItem_s& record) {
    switch (record.common.itemEnum) {
      case bif::dbBifSpecItem_ChildSectionBegin:
        Int("childStage", 8, record.childSectionBegin.childStage);
        break;
      case bif::dbBifSpecItem_BranchTemplate:
        BranchTemplate(0, record.branchTemplate);
        break;
      case bif::dbBifSpecItem_Branch: {
        const auto& b = record.branch;
        Aid("anim", 8, b.anim);
        Aid("animEvent", 16, b.animEvent);
        Aid("preGrowthAnim", 24, b.preGrowthAnim);
        Short("extremityJoint", 32, b.extremityJoint);
        Int("checkDiggableSurfaceHits", 36, b.checkDiggableSurfaceHits);
        Int("requiresCatalyst", 40, b.requiresCatalyst);
        Int("growthStage", 44, b.growthStage);
        Int("value", 48, b.value);
        Int("vertexPathBifUID", 52, b.vertexPathBifUID);
        Int("stopAnimAtEnd", 56, b.stopAnimAtEnd);
        Int("keepAnimOnClient", 60, b.keepAnimOnClient);
        Int("useOwnTemplate", 64, b.useOwnTemplate);
        BranchTemplate(72, b.ownTemplate);
        break;
      }
      case bif::dbBifSpecItem_FruitPointTemplate:
        FruitPointTemplate(0, record.fruitPointTemplate);
        break;
      case bif::dbBifSpecItem_FruitPoint: {
        const auto& p = record.fruitPoint;
        UShort("fruitLocator", 8, p.fruitLocator);
        Int("growthStage", 12, p.growthStage);
        Int("value", 16, p.value);
        Int("useOwnTemplate", 20, p.useOwnTemplate);
        FruitPointTemplate(24, p.ownTemplate);
        break;
      }
      case bif::dbBifSpecItem_Head: {
        const auto& h = record.head;
        Aid("attachedBranchAnimAid", 8, h.attachedBranchAnimAid);
        Short("foodSourceJoint", 16, h.foodSourceJoint);
        Int("useLocator", 20, h.useLocator);
        UShort("foodSourceLocator", 24, h.foodSourceLocator);
        UShort("positionalLocator", 26, h.positionalLocator);
        UShort("dirLocator", 28, h.dirLocator);
        for (uint32_t which = 0; which < bif::bifPartHeadAnim_MAX; ++which) {
          Aid("headAnimAid", 32 + 16 * which, h.headAnims.names[which].headAnimAid);
          Aid("headAnimEventAid", 40 + 16 * which, h.headAnims.names[which].headAnimEventAid);
        }
        Int("growthStage", 112, h.growthStage);
        Int("useOwnTemplate", 116, h.useOwnTemplate);
        HeadTemplate(120, h.ownTemplate);
        Int("switchId", 184, h.switchId);
        break;
      }
      case bif::dbBifSpecItem_HeadTemplate:
        HeadTemplate(0, record.headTemplate);
        break;
      case bif::dbBifSpecItem_PerchPath:
        Int("pathID", 8, record.perchPath.pathID);
        Int("destBifID", 12, record.perchPath.destBifID);
        break;
      case bif::dbBifSpecItem_VegBoostTemplate:
        VegBoostTemplate(0, record.vegBoostTemplate);
        break;
      case bif::dbBifSpecItem_VegBoost: {
        const auto& v = record.vegBoost;
        Aid("boostAnimAid", 8, v.boostAnimAid);
        Aid("boostAnimEventAid", 16, v.boostAnimEventAid);
        Aid("matureAnimAid", 24, v.matureAnimAid);
        Aid("matureAnimEventAid", 32, v.matureAnimEventAid);
        Int("useOwnTemplate", 40, v.useOwnTemplate);
        VegBoostTemplate(44, v.ownTemplate);
        break;
      }
      case bif::dbBifSpecItem_BudTemplate:
        BudTemplate(0, record.budTemplate);
        break;
      case bif::dbBifSpecItem_Bud: {
        const auto& b = record.bud;
        UShort("locator", 8, b.locator);
        Int("requiresCatalyst", 12, b.requiresCatalyst);
        Int("growthStage", 16, b.growthStage);
        Unsigned("catalystMask", 20, b.catalystMask);
        Int("useOwnTemplate", 24, b.useOwnTemplate);
        BudTemplate(28, b.ownTemplate);
        break;
      }
      case bif::dbBifSpecItem_VegetableTemplate:
        VegetableTemplate(0, record.vegetableTemplate);
        break;
      case bif::dbBifSpecItem_Vegetable: {
        const auto& v = record.vegetable;
        UShort("locatorFrom", 8, v.locatorFrom);
        UShort("locatorTo", 10, v.locatorTo);
        Int("switchId", 12, v.switchId);
        Int("useOwnTemplate", 16, v.useOwnTemplate);
        VegetableTemplate(20, v.ownTemplate);
        break;
      }
      default:
        break;  // the section items and Null: their kind alone
    }
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: bifspecpinata_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("bifspecpinata") == 0) {
    std::printf("bifspecpinata_check: skipped (no pack under %s or no bifspecpinata assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t items = 0, values = 0;
  for (uint32_t r = 0; r < index.Count(); ++r) {
    const native::assets::IndexRow& row = index.Row(r);
    if (row.type != "bifspecpinata") continue;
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
    if (!native::assets::kLoaderBifspecpinata.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", asset, problem.c_str());
      continue;
    }
    const auto* first = static_cast<const bif::dbBifSpecItem_s*>(loaded.data);
    const size_t recordCount = loaded.dataSize / sizeof(bif::dbBifSpecItem_s);
    const int before = failures.Count();

    // The pack's items, stepped by sizeOf as stage 1 steps them, beside the record's stepped by dbBifSpecItemNext.
    Compare compare{*block, failures, asset};
    const bif::dbBifSpecItem_s* record = first;
    size_t count = 0;
    for (size_t at = 0; count < kMaxItems; ++count) {
      if (block->size() < at + 8) {
        failures.Fail("%s: the pack's items run past its end", asset);
        break;
      }
      const uint32_t itemEnum = install::LoadBigU32(block->data() + at);
      const uint32_t size = install::LoadBigU32(block->data() + at + 4);
      if (size < 8 || block->size() < at + size) {
        failures.Fail("%s: the pack's item at +%zu runs past its end", asset, at);
        break;
      }
      if (count >= recordCount) {
        failures.Fail("%s: the record ends before the pack's item %zu", asset, count);
        break;
      }
      compare.item = count;
      compare.at = at;
      compare.Kind("itemEnum", 0, record->common.itemEnum);
      if (static_cast<uint32_t>(record->common.itemEnum) == itemEnum) compare.Item(*record);
      at += size;
      if (itemEnum == bif::dbBifSpecItem_Null) {
        ++count;
        break;
      }
      record = bif::dbBifSpecItemNext(record);
    }
    if (count != recordCount) failures.Fail("%s: %zu items, the pack's %zu", asset, recordCount, count);
    items += count;
    values += compare.values;
    loaded.release(loaded.data);
    if (failures.Count() == before) ++same;
  }

  std::printf("bifspecpinata_check: %u of %u bif specs the same as the pack (%llu items, %llu values compared)\n", same, assets, static_cast<unsigned long long>(items), static_cast<unsigned long long>(values));
  if (failures.Count() != 0) {
    std::printf("bifspecpinata_check: %d differences\n", failures.Count());
    return 1;
  }
  return 0;
}
