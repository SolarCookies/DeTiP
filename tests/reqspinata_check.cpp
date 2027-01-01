// reqspinata_check: the installed requirement assets, as the reqspinata loader gives them to the game (the native
// record, an array of requirements::reqAnimal_Structure_s ended by the End entry, game/requirements/
// requirements_types.h), against what stage 1 reads from the game's own pack (docs/native_install.md 10, Adding an
// asset type; the converter is install/converters/reqspinata.cpp, the loader assets/loaders/
// reqspinata.cpp).
//
// Stage 1 reads a requirement in place: its .data, a program of big endian entries its evaluator steps through by each
// test's size (reqsizeArray, 0x82BF7E00) up to the test 0 entry, each test reading its operands at fixed offsets of its
// entry. So for every reqspinata asset of the install's index.csv this reads the asset's caff from
// Beta/packed/debug_pack.bin (found through debug_hash.bin) with the installer's caff reader, steps through it as the
// evaluator does, loads content/reqspinata/<name>.json through the loader, and compares entry by entry and operand by
// operand:
//
// * the same number of entries, the record's last one the End entry, the pack's program ending exactly at its end;
// * each entry's test;
// * each operand the native readers read against the pack's value at the offset stage 1's readers read it (written
//   here from stage 1's tests, its requirements list and its other readers, not from the converter's layouts): words by
//   their bits, floats by their bits, the logical size bytes, aids by their eight bytes, the award pattern as text;
// * every byte of an entry no operand is read from zero in the pack, so the record leaves out nothing the asset holds.
//
// Usage: reqspinata_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no reqspinata assets.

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
#include "game/requirements/requirements_types.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderReqspinata;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace req = detip::native::requirements;

constexpr int kSkipped = 77;

// The bytes of each test's entry (reqsizeArray, 0x82BF7E00), by which stage 1's evaluator steps.
constexpr uint32_t kEntrySizes[req::kEntryTypes] = {8, 16, 8, 8, 8, 8, 8, 8, 32, 8, 40, 24, 24, 40, 80, 16, 16, 16, 16, 8, 16, 8, 56, 24, 16, 16, 8, 24, 16, 56, 136, 16, 16, 16, 8, 8, 16, 16, 8, 8, 16, 16, 8, 8};

// One entry of the pack held against its record: each operand compared with the pack's bytes at stage 1's offset, the
// bytes compared remembered so the rest can be checked to be zero.
class EntryCheck {
 public:
  EntryCheck(tests::Failures& failures, const std::string& asset, size_t index, const uint8_t* entry, uint32_t size) : failures_(failures), asset_(asset), index_(index), entry_(entry), covered_(size, false) {
    Cover(0, 4);  // the test word
  }

  void Word(const char* name, uint32_t offset, uint32_t value) {
    Cover(offset, 4);
    const uint32_t pack = detip::install::LoadBigU32(entry_ + offset);
    ++values_;
    if (pack != value) {
      failures_.Fail("%s: entry %zu %s (+%u) is %u, the pack's %u", asset_.c_str(), index_, name, offset, value, pack);
    }
  }
  void Word(const char* name, uint32_t offset, int32_t value) { Word(name, offset, static_cast<uint32_t>(value)); }
  void Float(const char* name, uint32_t offset, float value) { Word(name, offset, std::bit_cast<uint32_t>(value)); }

  void Byte(const char* name, uint32_t offset, uint8_t value) {
    Cover(offset, 1);
    ++values_;
    if (entry_[offset] != value) {
      failures_.Fail("%s: entry %zu %s (+%u) is %u, the pack's %u", asset_.c_str(), index_, name, offset, value, entry_[offset]);
    }
  }

  void Aid(const char* name, uint32_t offset, const uint8_t* value) {
    Cover(offset, 8);
    ++values_;
    if (std::memcmp(entry_ + offset, value, 8) != 0) {
      failures_.Fail("%s: entry %zu %s (+%u) is %016llx, the pack's %016llx", asset_.c_str(), index_, name, offset, static_cast<unsigned long long>(tests::AidOf(value)), static_cast<unsigned long long>(tests::AidOf(entry_ + offset)));
    }
  }

  void Text(const char* name, uint32_t offset, const char* value, uint32_t room) {
    Cover(offset, room);
    ++values_;
    if (std::memcmp(entry_ + offset, value, room) != 0) {
      failures_.Fail("%s: entry %zu %s (+%u) is \"%.*s\", the pack's \"%.*s\"", asset_.c_str(), index_, name, offset, static_cast<int>(room), value, static_cast<int>(room), reinterpret_cast<const char*>(entry_ + offset));
    }
  }

  // Every byte no operand was read from must be zero in the pack.
  void Rest() {
    for (size_t i = 0; i < covered_.size(); ++i) {
      if (!covered_[i] && entry_[i] != 0) {
        failures_.Fail("%s: entry %zu has byte +%zu (%02x) the record does not hold", asset_.c_str(), index_, i, entry_[i]);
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
  const uint8_t* entry_;
  std::vector<bool> covered_;
  uint32_t values_ = 0;
};

// The target filters of TargetIsOfType, TargetIsOfClass and TargetIsOfTagGroup (requirementsMetTargetIsOfType and
// TargetPasses): residency +4, the actor's +8, the size class +12, the maturity mask +16, the mode +20.
template <typename Target>
void TargetFilter(EntryCheck& c, const Target& x) {
  c.Word("residency", 4, x.residency);
  c.Word("myResidency", 8, x.myResidency);
  c.Word("state", 12, x.state);
  c.Word("maturityMask", 16, x.maturityMask);
  c.Word("when", 20, x.when);
}

// An entry's operands at the offsets stage 1 reads them.
void CheckOperands(EntryCheck& c, const req::reqAnimal_Structure_s& e) {
  switch (e.type) {
    case req::kEntryTimeIsBetween:  // meTimeIsBetween: the start hour +4, the end hour +8
      c.Float("after", 4, e.timeIsBetween.after);
      c.Float("before", 8, e.timeIsBetween.before);
      c.Word("weight", 12, e.timeIsBetween.weight);
      break;
    case req::kEntrySectionEnd:
      c.Word("weightLimit", 4, e.endSection.weightLimit);
      break;
    case req::kEntryGardenSurfaceCoverMultipleTagGroup:  // the cover wanted +4, the tag group +24
      c.Word("area", 4, e.gardenSurfaceCoverMultipleTagGroup.area);
      c.Word("numberPatchesReq", 8, e.gardenSurfaceCoverMultipleTagGroup.numberPatchesReq);
      c.Word("minimumPatchSize", 12, e.gardenSurfaceCoverMultipleTagGroup.minimumPatchSize);
      c.Word("unoccupied", 16, e.gardenSurfaceCoverMultipleTagGroup.unoccupied);
      c.Aid("surfaceTagGroup", 24, e.gardenSurfaceCoverMultipleTagGroup.surfaceTagGroup);
      break;
    case req::kEntryPlayerHasAttainedLevel:
    case req::kEntryLocalPlayerHasAttainedLevel:  // the level +4
      c.Word("level", 4, e.playerHasAttainedLevel.level);
      break;
    case req::kEntryTargetIsOfType:  // the filters, the tag +24, the limit +32, the variant +36
      TargetFilter(c, e.targetIsOfType);
      c.Word("tag", 24, e.targetIsOfType.tag);
      c.Word("unknown28", 28, e.targetIsOfType.unknown28);
      c.Word("maxEatenToday", 32, e.targetIsOfType.maxEatenToday);
      c.Word("variant", 36, e.targetIsOfType.variant);
      break;
    case req::kEntryTargetIsOfClass:  // the filters, the class +24, the limit +32
      TargetFilter(c, e.targetIsOfClass);
      c.Word("tagClass", 24, e.targetIsOfClass.tagClass);
      c.Word("unknown28", 28, e.targetIsOfClass.unknown28);
      c.Word("maxEatenToday", 32, e.targetIsOfClass.maxEatenToday);
      c.Word("variant", 36, e.targetIsOfClass.variant);
      break;
    case req::kEntryTargetIsLogicallySmaller:  // residency +4, size class +8, maturity +12, the size byte +16
      c.Word("residency", 4, e.targetIsLogicallySmaller.residency);
      c.Word("state", 8, e.targetIsLogicallySmaller.state);
      c.Word("maturityMask", 12, e.targetIsLogicallySmaller.maturityMask);
      c.Byte("smallerThan", 16, e.targetIsLogicallySmaller.smallerThan);
      c.Word("weight", 20, e.targetIsLogicallySmaller.weight);
      break;
    case req::kEntryTargetIsLogicallyLarger:
      c.Word("residency", 4, e.targetIsLogicallyLarger.residency);
      c.Word("state", 8, e.targetIsLogicallyLarger.state);
      c.Word("maturityMask", 12, e.targetIsLogicallyLarger.maturityMask);
      c.Byte("largerThan", 16, e.targetIsLogicallyLarger.largerThan);
      c.Word("weight", 20, e.targetIsLogicallyLarger.weight);
      break;
    case req::kEntryGardenContainsTagGroup: {  // meGardenContainsTagGroup, meCountNumObjectsUpToLimit, CountSceneObjects
      const req::reqAnimal_GardenContainsTagGroup_s& x = e.gardenContainsTagGroup;
      c.Word("inForest", 4, x.inForest);
      c.Word("inPerimeter", 8, x.inPerimeter);
      c.Word("inGarden", 12, x.inGarden);
      c.Word("number", 16, x.number);
      c.Word("residency", 20, x.residency);
      c.Word("state", 24, x.state);
      c.Word("maturity", 28, x.maturity);
      c.Word("value", 32, x.value);
      c.Word("level", 36, x.level);
      c.Word("size", 40, x.size);
      c.Aid("taggroup", 48, x.taggroup);
      c.Aid("altTaggroup", 56, x.altTaggroup);
      c.Word("owner", 64, x.owner);
      c.Word("countType", 68, x.countType);
      c.Word("accessoryTag", 72, x.accessoryTag);
      c.Word("weight", 76, x.weight);
      break;
    }
    case req::kEntryPlayerPoints:
    case req::kEntryLocalPlayerPoints:  // CompareAgainst(+4, have, +8)
      c.Word("operatorOption", 4, e.playerPoints.operatorOption);
      c.Word("points", 8, e.playerPoints.points);
      c.Word("weight", 12, e.playerPoints.weight);
      break;
    case req::kEntryPlayerHasAward:  // assetIdGetNameCopy(entry + 8)
      c.Aid("aidRequirements", 8, e.playerHasAward.aidRequirements);
      break;
    case req::kEntryPlayerHasCredits:
    case req::kEntryLocalPlayerHasCredits:  // the type +4, the credits +8
      c.Word("operatorOption", 4, e.playerHasCredits.operatorOption);
      c.Word("credits", 8, e.playerHasCredits.credits);
      c.Word("weight", 12, e.playerHasCredits.weight);
      break;
    case req::kEntryActorHasEatenRequiredAmountOfAvatars:
      c.Word("number", 4, e.actorHasEatenRequiredAmountOfAvatars.number);
      c.Word("tag", 8, e.actorHasEatenRequiredAmountOfAvatars.tag);
      c.Word("weight", 12, e.actorHasEatenRequiredAmountOfAvatars.weight);
      break;
    case req::kEntryGardenHasEnoughSpace:
      c.Word("number", 4, e.gardenHasEnoughSpace.number);
      break;
    case req::kEntryInsertRequirementAsset:  // assetIdGetNameCopy(entry + 8)
      c.Aid("reqAid", 8, e.insertRequirementAsset.reqAid);
      break;
    case req::kEntryAnimalHasAccessory:  // the accessory's tag +4
      c.Word("tag", 4, e.animalHasAccessory.tag);
      break;
    case req::kEntryAnimalCheckEvents: {  // meAnimalCheckEvents, requirementsMetResetMemory
      const req::reqAnimal_AnimalCheckEvents_s& x = e.animalCheckEvents;
      c.Word("maturity", 4, x.maturity);
      c.Word("state", 8, x.state);
      c.Word("eventId", 12, x.eventId);
      c.Word("number", 16, x.number);
      c.Aid("taggroup", 24, x.taggroup);
      c.Word("thisVisit", 32, x.thisVisit);
      c.Word("value", 36, x.value);
      c.Word("level", 40, x.level);
      c.Word("size", 44, x.size);
      c.Word("variant", 48, x.variant);
      c.Word("weight", 52, x.weight);
      break;
    }
    case req::kEntryGameTimeReached:  // days +4, weeks +8, years +12, at night +16
      c.Word("days", 4, e.gameTimeReached.days);
      c.Word("weeks", 8, e.gameTimeReached.weeks);
      c.Word("years", 12, e.gameTimeReached.years);
      c.Word("onlyAtNight", 16, e.gameTimeReached.onlyAtNight);
      c.Word("weight", 20, e.gameTimeReached.weight);
      break;
    case req::kEntryGamePlayTimeReached:
    case req::kEntryLocalGamePlayTimeReached:
    case req::kEntryOnlineGamePlayTimeReached:  // (+8 * 60 + +4) minutes
      c.Word("minutes", 4, e.gamePlayTimeReached.minutes);
      c.Word("hours", 8, e.gamePlayTimeReached.hours);
      c.Word("weight", 12, e.gamePlayTimeReached.weight);
      break;
    case req::kEntryCouchSocialGamePlayTimeReached:  // (+8 * 60 + +4) seconds
      c.Word("seconds", 4, e.couchSocialGamePlayTimeReached.seconds);
      c.Word("minutes", 8, e.couchSocialGamePlayTimeReached.minutes);
      c.Word("weight", 12, e.couchSocialGamePlayTimeReached.weight);
      break;
    case req::kEntryGardenSurfaceCoverSingle:  // the cover wanted +4, the tag +12
      c.Word("area", 4, e.gardenSurfaceCoverSingle.area);
      c.Word("unoccupied", 8, e.gardenSurfaceCoverSingle.unoccupied);
      c.Word("tag", 12, e.gardenSurfaceCoverSingle.tag);
      break;
    case req::kEntryGardenValue:  // the value +4
      c.Word("value", 4, e.gardenValue.value);
      break;
    case req::kEntryGardenSurfaceCoverMultiple:  // the cover wanted +4, the tag +20
      c.Word("area", 4, e.gardenSurfaceCoverMultiple.area);
      c.Word("numberPatchesReq", 8, e.gardenSurfaceCoverMultiple.numberPatchesReq);
      c.Word("minimumPatchSize", 12, e.gardenSurfaceCoverMultiple.minimumPatchSize);
      c.Word("unoccupied", 16, e.gardenSurfaceCoverMultiple.unoccupied);
      c.Word("tag", 20, e.gardenSurfaceCoverMultiple.tag);
      break;
    case req::kEntryPlayerHasEvent:  // the event +4, the count +8, the tag +12
      c.Word("eventId", 4, e.playerHasEvent.eventId);
      c.Word("count", 8, e.playerHasEvent.count);
      c.Word("tag", 12, e.playerHasEvent.tag);
      break;
    case req::kEntryTargetIsOfTagGroup:  // the filters, the groups +24 and +40, the variant +32, the limit +52
      TargetFilter(c, e.targetIsOfTagGroup);
      c.Aid("taggroup", 24, e.targetIsOfTagGroup.taggroup);
      c.Word("variant", 32, e.targetIsOfTagGroup.variant);
      c.Aid("altTaggroup", 40, e.targetIsOfTagGroup.altTaggroup);
      c.Word("unknown48", 48, e.targetIsOfTagGroup.unknown48);
      c.Word("maxEatenToday", 52, e.targetIsOfTagGroup.maxEatenToday);
      break;
    case req::kEntryPlayerHasAwardFilter:  // the count +4, the pattern +8
      c.Word("count", 4, e.playerHasAwardFilter.count);
      c.Text("aidRequirements", 8, e.playerHasAwardFilter.aidRequirements, req::kReqPatternChars);
      break;
    case req::kEntryPlayerHasStat:  // the stat +4, the count +8
      c.Word("stat", 4, e.playerHasStat.stat);
      c.Word("count", 8, e.playerHasStat.count);
      c.Word("weight", 12, e.playerHasStat.weight);
      break;
    case req::kEntryAnimalGeneratorFlagSet:  // the tag +4, the flag +8
      c.Word("tag", 4, e.animalGeneratorFlagSet.tag);
      c.Word("resident", 8, e.animalGeneratorFlagSet.resident);
      c.Word("weight", 12, e.animalGeneratorFlagSet.weight);
      break;
    case req::kEntryPlayerIsClient:
      c.Word("weight", 4, e.playerIsClient.weight);
      break;
    case req::kEntryCurrentGardenIsOfType:  // the type +4 (and garden_budget's level test)
      c.Word("id", 4, e.currentGardenIsOfType.id);
      break;
    case req::kEntryDummy:  // the tag +4 (the requirements list's information line)
      c.Word("tag", 4, e.dummy.tag);
      break;
    case req::kEntrySelfIsOfTag:  // the tag +4
      c.Word("tag", 4, e.selfIsOfTag.tag);
      break;
    case req::kEntryLearntTrick:  // the count +4
      c.Word("tricks", 4, e.learntTrick.tricks);
      break;
    default:  // the End, the sections' begin, DoesNotJustComeIn and the logic entries read nothing
      break;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: reqspinata_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("reqspinata") == 0) {
    std::printf("reqspinata_check: skipped (no pack under %s or no reqspinata assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t assets = 0, same = 0;
  uint64_t entries = 0, values = 0, bytes = 0;
  std::map<uint32_t, uint64_t> tests;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "reqspinata") continue;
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
    if (!native::assets::kLoaderReqspinata.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto* record = static_cast<const req::reqAnimal_Structure_s*>(loaded.data);
    const size_t count = loaded.dataSize / sizeof(req::reqAnimal_Structure_s);
    const int before = failures.Count();
    bytes += block->size();

    // The program stepped as stage 1's evaluator steps it, entry by entry beside the record's.
    size_t at = 0, e = 0;
    bool ended = false;
    while (!ended) {
      if (at + 4 > block->size()) {
        failures.Fail("%s: the pack's program has no End entry", row.name.c_str());
        break;
      }
      const uint32_t type = detip::install::LoadBigU32(block->data() + at);
      if (type >= req::kEntryTypes || at + kEntrySizes[type] > block->size()) {
        failures.Fail("%s: the pack's entry %zu (+%zu) is of test %u, which no test is or runs past the end", row.name.c_str(), e, at, type);
        break;
      }
      if (e >= count) {
        failures.Fail("%s: the record has %zu entries, the pack more", row.name.c_str(), count);
        break;
      }
      const req::reqAnimal_Structure_s& entry = record[e];
      if (entry.type != type) {
        failures.Fail("%s: entry %zu is %s, the pack's %s", row.name.c_str(), e, entry.type < req::kEntryTypes ? req::kRequirementTestNames[entry.type] : "no test", req::kRequirementTestNames[type]);
        break;
      }
      EntryCheck check(failures, row.name, e, block->data() + at, kEntrySizes[type]);
      CheckOperands(check, entry);
      check.Rest();
      values += check.Values();
      ++tests[type];
      at += kEntrySizes[type];
      ++e;
      ended = type == req::kEntryEnd;
    }
    if (ended && at != block->size()) {
      failures.Fail("%s: the pack's program ends at +%zu, its asset at +%zu", row.name.c_str(), at, block->size());
    }
    if (ended && e != count) {
      failures.Fail("%s: the record has %zu entries, the pack %zu", row.name.c_str(), count, e);
    }
    entries += e;
    if (failures.Count() == before) ++same;
    native::Free(loaded.data);  // one block from the native allocator (the loader gives no release)
  }

  std::printf("reqspinata: %u assets, %u the same as the pack entry by entry, %llu entries (the End ones included), %llu operands compared, %llu bytes\n", assets, same, static_cast<unsigned long long>(entries), static_cast<unsigned long long>(values), static_cast<unsigned long long>(bytes));
  for (const auto& [type, count] : tests) std::printf("  %s: %llu\n", req::kRequirementTestNames[type], static_cast<unsigned long long>(count));
  if (failures.Count() > 0) {
    std::printf("reqspinata_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("reqspinata_check: all match\n");
  return 0;
}
