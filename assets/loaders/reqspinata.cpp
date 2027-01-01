// The reqspinata loader: a requirement asset (a species' or helper's requirement to visit, stay, mate and the rest, an
// award's, a shop's or a challenge's requirement), installed as content/reqspinata/<name>.json by the installer's
// reqspinata converter (install/converters/reqspinata.cpp, docs/native_install.md 2.4 and 10.4), given to the
// game as its native record: the program's entries, one reqAnimal_Structure_s each (game/requirements/
// requirements_types.h), in one block, the End entry last. The requirements manager, the awards, the challenges and
// the garden open it through assetManOpen and step through the entries one record at a time.
//
// The json gives the entries in order, each its test by name and its operands by the record's member names:
//
//   {"asset": "aid_reqspinata_pinata_awards_shop_unlock_postoffice", "aid": "...",
//    "entries": [{"test": "BeginSection"}, {"test": "PlayerHasAttainedLevel", "level": 3}, ...]}
//
// A test is one of RequirementsIdStrings (kRequirementTestNames) other than "Null": the program ends after its last
// entry, where the loader adds the End entry. Every operand its test has is read by name at its own width and kind:
// words whole numbers in their range, floats numbers (or the bits of a value that is not a finite number as
// "0x7fc00000"), an asset id the name of an asset of the install (16 hex digits for one none has, empty for none), the
// award filter's pattern text of at most 127 characters. A json lacking operands is refused naming every one it lacks
// (with its entry's place); a value its operand cannot hold, or a test no entry can be, is refused naming it. Fields
// the test does not have are not read.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "core/native_alloc.h"
#include "game/requirements/requirements_types.h"

namespace detip::native::assets {

namespace {

namespace req = requirements;

// Reads an entry's operands from its json object by name, noting every name the object lacks and the first value that
// does not fit.
class EntryFill {
 public:
  EntryFill(const Index& index, std::vector<std::string>& missing, std::string& error) : index_(index), missing_(missing), error_(error) {}

  // The entry the next reads are for: its json object and its place ("entries[3] (GardenValue)").
  void Begin(const nlohmann::json& object, std::string where) {
    object_ = &object;
    where_ = std::move(where);
  }

  void Read(std::string_view name, int32_t& out) { Whole(name, &out, INT32_MIN, INT32_MAX); }
  void Read(std::string_view name, uint32_t& out) { Whole(name, &out, 0, UINT32_MAX); }
  void Read(std::string_view name, uint8_t& out) { Whole(name, &out, 0, UINT8_MAX); }

  void Read(std::string_view name, float& out) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (value->is_number()) {
      out = value->get<float>();
    } else if (!value->is_string() || !records::ParseFloat(value->get_ref<const std::string&>(), &out)) {
      Bad(name, "not a number");
    }
  }

  // An asset id: the eight bytes native modules keep, zero for an empty name.
  void Read(std::string_view name, uint8_t (&out)[req::kReqAidBytes]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    uint64_t aid = 0;
    const bool text = value->is_string();
    const bool empty = text && value->get_ref<const std::string&>().empty();
    if (!text || (!empty && !records::ParseAid(value->get_ref<const std::string&>(), index_, &aid))) {
      Bad(name, "not an asset of the install or 16 hex digits");
    }
    records::StoreAid(out, aid);
  }

  // Text of at most N - 1 characters, the rest of the array zero.
  template <size_t N>
  void Read(std::string_view name, char (&out)[N]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_string() || value->get_ref<const std::string&>().size() >= N) {
      Bad(name, std::format("not text of at most {} characters", N - 1));
      return;
    }
    const std::string& text = value->get_ref<const std::string&>();
    std::memset(out, 0, N);
    std::memcpy(out, text.data(), text.size());
  }

  void Bad(std::string_view name, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("{} \"{}\": {}", where_, name, why);
    }
  }

 private:
  const nlohmann::json* Need(std::string_view name) {
    const auto found = object_->find(std::string(name));
    if (found == object_->end()) {
      missing_.push_back(std::format("{} \"{}\"", where_, name));
      return nullptr;
    }
    return &*found;
  }

  template <typename T>
  void Whole(std::string_view name, T* out, int64_t low, int64_t high) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_number_integer()) {
      Bad(name, "not a whole number");
      return;
    }
    const int64_t number = value->get<int64_t>();
    if (number < low || number > high) {
      Bad(name, std::format("{} is out of its range", number));
      return;
    }
    *out = static_cast<T>(number);
  }

  const Index& index_;
  std::vector<std::string>& missing_;
  std::string& error_;
  const nlohmann::json* object_ = nullptr;
  std::string where_;
};

// ---------------------------------------------------------------------------------------------------------------------
// The operands of each test, by member name (the members of game/requirements/requirements_types.h)
// ---------------------------------------------------------------------------------------------------------------------

using FillFunc = void (*)(EntryFill& f, req::reqAnimal_Structure_s& e);

void FillNone(EntryFill&, req::reqAnimal_Structure_s&) {}

void FillTimeIsBetween(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_TimeIsBetween_s& x = e.timeIsBetween;
  f.Read("after", x.after);
  f.Read("before", x.before);
  f.Read("weight", x.weight);
}

void FillEndSection(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("weightLimit", e.endSection.weightLimit);
}

void FillGardenSurfaceCoverMultipleTagGroup(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_GardenSurfaceCoverMultipleTagGroup_s& x = e.gardenSurfaceCoverMultipleTagGroup;
  f.Read("area", x.area);
  f.Read("numberPatchesReq", x.numberPatchesReq);
  f.Read("minimumPatchSize", x.minimumPatchSize);
  f.Read("unoccupied", x.unoccupied);
  f.Read("surfaceTagGroup", x.surfaceTagGroup);
}

void FillPlayerHasAttainedLevel(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("level", e.playerHasAttainedLevel.level);
}

void FillTargetIsOfType(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_TargetIsOfType_s& x = e.targetIsOfType;
  f.Read("residency", x.residency);
  f.Read("myResidency", x.myResidency);
  f.Read("state", x.state);
  f.Read("maturityMask", x.maturityMask);
  f.Read("when", x.when);
  f.Read("tag", x.tag);
  f.Read("unknown28", x.unknown28);
  f.Read("maxEatenToday", x.maxEatenToday);
  f.Read("variant", x.variant);
}

void FillTargetIsLogicallySmaller(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_TargetIsLogicallySmaller_s& x = e.targetIsLogicallySmaller;
  f.Read("residency", x.residency);
  f.Read("state", x.state);
  f.Read("maturityMask", x.maturityMask);
  f.Read("smallerThan", x.smallerThan);
  f.Read("weight", x.weight);
}

void FillTargetIsLogicallyLarger(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_TargetIsLogicallyLarger_s& x = e.targetIsLogicallyLarger;
  f.Read("residency", x.residency);
  f.Read("state", x.state);
  f.Read("maturityMask", x.maturityMask);
  f.Read("largerThan", x.largerThan);
  f.Read("weight", x.weight);
}

void FillTargetIsOfClass(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_TargetIsOfClass_s& x = e.targetIsOfClass;
  f.Read("residency", x.residency);
  f.Read("myResidency", x.myResidency);
  f.Read("state", x.state);
  f.Read("maturityMask", x.maturityMask);
  f.Read("when", x.when);
  f.Read("tagClass", x.tagClass);
  f.Read("unknown28", x.unknown28);
  f.Read("maxEatenToday", x.maxEatenToday);
  f.Read("variant", x.variant);
}

void FillGardenContainsTagGroup(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_GardenContainsTagGroup_s& x = e.gardenContainsTagGroup;
  f.Read("inForest", x.inForest);
  f.Read("inPerimeter", x.inPerimeter);
  f.Read("inGarden", x.inGarden);
  f.Read("number", x.number);
  f.Read("residency", x.residency);
  f.Read("state", x.state);
  f.Read("maturity", x.maturity);
  f.Read("value", x.value);
  f.Read("level", x.level);
  f.Read("size", x.size);
  f.Read("taggroup", x.taggroup);
  f.Read("altTaggroup", x.altTaggroup);
  f.Read("owner", x.owner);
  f.Read("countType", x.countType);
  f.Read("accessoryTag", x.accessoryTag);
  f.Read("weight", x.weight);
}

void FillPlayerPoints(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_PlayerPoints_s& x = e.playerPoints;
  f.Read("operatorOption", x.operatorOption);
  f.Read("points", x.points);
  f.Read("weight", x.weight);
}

void FillPlayerHasAward(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("aidRequirements", e.playerHasAward.aidRequirements);
}

void FillPlayerHasCredits(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_PlayerHasCredits_s& x = e.playerHasCredits;
  f.Read("operatorOption", x.operatorOption);
  f.Read("credits", x.credits);
  f.Read("weight", x.weight);
}

void FillActorHasEatenRequiredAmountOfAvatars(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_ActorHasEatenRequiredAmountOfAvatars_s& x = e.actorHasEatenRequiredAmountOfAvatars;
  f.Read("number", x.number);
  f.Read("tag", x.tag);
  f.Read("weight", x.weight);
}

void FillGardenHasEnoughSpace(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("number", e.gardenHasEnoughSpace.number);
}

void FillInsertRequirementAsset(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("reqAid", e.insertRequirementAsset.reqAid);
}

void FillAnimalHasAccessory(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("tag", e.animalHasAccessory.tag);
}

void FillAnimalCheckEvents(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_AnimalCheckEvents_s& x = e.animalCheckEvents;
  f.Read("maturity", x.maturity);
  f.Read("state", x.state);
  f.Read("eventId", x.eventId);
  f.Read("number", x.number);
  f.Read("taggroup", x.taggroup);
  f.Read("thisVisit", x.thisVisit);
  f.Read("value", x.value);
  f.Read("level", x.level);
  f.Read("size", x.size);
  f.Read("variant", x.variant);
  f.Read("weight", x.weight);
}

void FillGameTimeReached(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_GameTimeReached_s& x = e.gameTimeReached;
  f.Read("days", x.days);
  f.Read("weeks", x.weeks);
  f.Read("years", x.years);
  f.Read("onlyAtNight", x.onlyAtNight);
  f.Read("weight", x.weight);
}

void FillGamePlayTimeReached(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_GamePlayTimeReached_s& x = e.gamePlayTimeReached;
  f.Read("minutes", x.minutes);
  f.Read("hours", x.hours);
  f.Read("weight", x.weight);
}

void FillCouchSocialGamePlayTimeReached(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_CouchSocialGamePlayTimeReached_s& x = e.couchSocialGamePlayTimeReached;
  f.Read("seconds", x.seconds);
  f.Read("minutes", x.minutes);
  f.Read("weight", x.weight);
}

void FillGardenSurfaceCoverSingle(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_GardenSurfaceCoverSingle_s& x = e.gardenSurfaceCoverSingle;
  f.Read("area", x.area);
  f.Read("unoccupied", x.unoccupied);
  f.Read("tag", x.tag);
}

void FillGardenValue(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("value", e.gardenValue.value);
}

void FillGardenSurfaceCoverMultiple(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_GardenSurfaceCoverMultiple_s& x = e.gardenSurfaceCoverMultiple;
  f.Read("area", x.area);
  f.Read("numberPatchesReq", x.numberPatchesReq);
  f.Read("minimumPatchSize", x.minimumPatchSize);
  f.Read("unoccupied", x.unoccupied);
  f.Read("tag", x.tag);
}

void FillPlayerHasEvent(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_PlayerHasEvent_s& x = e.playerHasEvent;
  f.Read("eventId", x.eventId);
  f.Read("count", x.count);
  f.Read("tag", x.tag);
}

void FillTargetIsOfTagGroup(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_TargetIsOfTagGroup_s& x = e.targetIsOfTagGroup;
  f.Read("residency", x.residency);
  f.Read("myResidency", x.myResidency);
  f.Read("state", x.state);
  f.Read("maturityMask", x.maturityMask);
  f.Read("when", x.when);
  f.Read("taggroup", x.taggroup);
  f.Read("variant", x.variant);
  f.Read("altTaggroup", x.altTaggroup);
  f.Read("unknown48", x.unknown48);
  f.Read("maxEatenToday", x.maxEatenToday);
}

void FillPlayerHasAwardFilter(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_PlayerHasAwardFilter_s& x = e.playerHasAwardFilter;
  f.Read("count", x.count);
  f.Read("aidRequirements", x.aidRequirements);
}

void FillPlayerHasStat(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_PlayerHasStat_s& x = e.playerHasStat;
  f.Read("stat", x.stat);
  f.Read("count", x.count);
  f.Read("weight", x.weight);
}

void FillAnimalGeneratorFlagSet(EntryFill& f, req::reqAnimal_Structure_s& e) {
  req::reqAnimal_AnimalGeneratorFlagSet_s& x = e.animalGeneratorFlagSet;
  f.Read("tag", x.tag);
  f.Read("resident", x.resident);
  f.Read("weight", x.weight);
}

void FillPlayerIsClient(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("weight", e.playerIsClient.weight);
}

void FillCurrentGardenIsOfType(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("id", e.currentGardenIsOfType.id);
}

void FillDummy(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("tag", e.dummy.tag);
}

void FillSelfIsOfTag(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("tag", e.selfIsOfTag.tag);
}

void FillLearntTrick(EntryFill& f, req::reqAnimal_Structure_s& e) {
  f.Read("tricks", e.learntTrick.tricks);
}

// The fill of each test, by its number (reqAnimalType).
constexpr FillFunc kFills[req::kEntryTypes] = {
    FillNone,                                  // Null (the End, which the json does not hold)
    FillTimeIsBetween,                         // 1
    FillNone,                                  // DoesNotJustComeIn
    FillNone,                                  // BeginSection
    FillEndSection,                            // 4
    FillNone,                                  // And
    FillNone,                                  // Or
    FillNone,                                  // Not
    FillGardenSurfaceCoverMultipleTagGroup,    // 8
    FillPlayerHasAttainedLevel,                // 9
    FillTargetIsOfType,                        // 10
    FillTargetIsLogicallySmaller,              // 11
    FillTargetIsLogicallyLarger,               // 12
    FillTargetIsOfClass,                       // 13
    FillGardenContainsTagGroup,                // 14
    FillPlayerPoints,                          // 15
    FillPlayerHasAward,                        // 16
    FillPlayerHasCredits,                      // 17
    FillActorHasEatenRequiredAmountOfAvatars,  // 18
    FillGardenHasEnoughSpace,                  // 19
    FillInsertRequirementAsset,                // 20
    FillAnimalHasAccessory,                    // 21
    FillAnimalCheckEvents,                     // 22
    FillGameTimeReached,                       // 23
    FillGamePlayTimeReached,                   // 24
    FillGardenSurfaceCoverSingle,              // 25
    FillGardenValue,                           // 26
    FillGardenSurfaceCoverMultiple,            // 27
    FillPlayerHasEvent,                        // 28
    FillTargetIsOfTagGroup,                    // 29
    FillPlayerHasAwardFilter,                  // 30
    FillPlayerHasStat,                         // 31
    FillAnimalGeneratorFlagSet,                // 32
    FillPlayerPoints,                          // 33 LocalPlayerPoints
    FillPlayerHasAttainedLevel,                // 34 LocalPlayerHasAttainedLevel
    FillPlayerIsClient,                        // 35
    FillPlayerHasCredits,                      // 36 LocalPlayerHasCredits
    FillGamePlayTimeReached,                   // 37 LocalGamePlayTimeReached
    FillCurrentGardenIsOfType,                 // 38
    FillDummy,                                 // 39
    FillGamePlayTimeReached,                   // 40 OnlineGamePlayTimeReached
    FillCouchSocialGamePlayTimeReached,        // 41
    FillSelfIsOfTag,                           // 42
    FillLearntTrick,                           // 43
};

// The test of a name, kEntryTypes for none (the End's "Null" is no test an entry of the json can be).
uint32_t TestOf(std::string_view name) {
  for (uint32_t type = req::kEntryEnd + 1; type < req::kEntryTypes; ++type) {
    if (name == req::kRequirementTestNames[type]) {
      return type;
    }
  }
  return req::kEntryTypes;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("entries") || !json["entries"].is_array()) {
    *problem = request.file.string() + " is not a requirement's json (entries)";
    return false;
  }
  const nlohmann::json& entries = json["entries"];
  // The entries and the End after them, in one block of plain records.
  const size_t count = entries.size() + 1;
  const size_t bytes = count * sizeof(req::reqAnimal_Structure_s);
  auto* program = static_cast<req::reqAnimal_Structure_s*>(AllocateCleared(bytes, alignof(req::reqAnimal_Structure_s)));
  if (program == nullptr) {
    *problem = "out of memory";
    return false;
  }
  std::vector<std::string> missing;
  std::string error;
  EntryFill fill(request.index, missing, error);
  for (size_t i = 0; i < entries.size(); ++i) {
    const nlohmann::json& object = entries[i];
    const nlohmann::json* test = object.is_object() && object.contains("test") ? &object["test"] : nullptr;
    const uint32_t type = test != nullptr && test->is_string() ? TestOf(test->get_ref<const std::string&>()) : req::kEntryTypes;
    if (type == req::kEntryTypes) {
      if (error.empty()) {
        error = std::format("entries[{}] is no test (its \"test\" must be one of the tests' names other than Null)", i);
      }
      continue;
    }
    program[i].type = type;
    fill.Begin(object, std::format("entries[{}] ({})", i, req::kRequirementTestNames[type]));
    kFills[type](fill, program[i]);
  }
  program[entries.size()].type = req::kEntryEnd;
  if (!missing.empty()) {
    std::string names;
    for (const std::string& name : missing) {
      names += std::format("{}{}", names.empty() ? "" : ", ", name);
    }
    *problem = std::format("{} lacks the operand{} {}", request.file.string(), missing.size() == 1 ? "" : "s", names);
  } else if (!error.empty()) {
    *problem = std::format("{}: {}", request.file.string(), error);
  }
  if (!problem->empty()) {
    Free(program);
    return false;
  }
  out.kind = kKindRecords;
  out.data = program;
  out.dataSize = static_cast<uint32_t>(bytes);
  out.release = nullptr;  // one block from the native allocator
  return true;
}

}  // namespace

extern const Loader kLoaderReqspinata;
const Loader kLoaderReqspinata{
    .type = "reqspinata",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
