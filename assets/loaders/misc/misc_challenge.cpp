// The misc loader's kinds of the challenge requirements and settings (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/challenge/challenge_requirement_inst.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool ChallengeRequirements(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  challenge::challengeRequirementList_s list;
  const uint32_t count = fields.Count("records");
  for (uint32_t i = 0; i < count; ++i) {
    challenge::challengeRequirementRecord_s record{};
    fields.Read(Fields::Item("records", i, "kind"), record.kind);
    if (record.kind == 0) {
      break;
    }
    if (record.kind == challenge::kChallengeRecordCountry) {
      challenge::challengeRequirementCountryRecord_s& country = record.country;
      fields.Read(Fields::Item("records", i, "country"), country.country);
      fields.Read(Fields::Item("records", i, "continent"), country.continent);
      fields.Read(Fields::Item("records", i, "aidsPattern"), country.aidsPattern);
      fields.Read(Fields::Item("records", i, "namesPattern"), country.namesPattern);
      fields.Read(Fields::Item("records", i, "value"), country.value);
    } else if (record.kind == challenge::kChallengeRecordTutorial) {
      challenge::challengeRequirementTutorialRecord_s& tutorial = record.tutorial;
      fields.Aid(Fields::Item("records", i, "aid"), tutorial.aid);
      fields.Aid(Fields::Item("records", i, "aid10"), tutorial.aid10);
      fields.Aid(Fields::Item("records", i, "aid18"), tutorial.aid18);
      fields.Aid(Fields::Item("records", i, "aid20"), tutorial.aid20);
      fields.Aid(Fields::Item("records", i, "aid28"), tutorial.aid28);
      fields.Aid(Fields::Item("records", i, "aid30"), tutorial.aid30);
      fields.Read(Fields::Item("records", i, "word38"), tutorial.word38);
      fields.Aid(Fields::Item("records", i, "aid40"), tutorial.aid40);
    }
    list.records.push_back(std::move(record));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list) + list.records.size() * sizeof(challenge::challengeRequirementRecord_s));
  return fields.Give(std::move(list), bytes, out, problem);
}

// The challenges' settings (aid_misc_pinata_challenges_setup), which the challenges controller copies whole.
bool ChallengeSettings(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::scenecontrol::entitySceneControlPinataChallengesSettings_s settings{};
  fields.Read("leastMinutes", settings.leastMinutes);
  fields.Read("mostMinutes", settings.mostMinutes);
  fields.Read("reward", settings.reward);
  fields.Read("factoryOpens", settings.factoryOpens);
  fields.Read("factoryLevel", settings.factoryLevel);
  fields.Read("bonusResult13", settings.bonusResult13);
  fields.Read("bonusResult2", settings.bonusResult2);
  fields.Read("goal", settings.goal);
  return fields.Give(std::move(settings), static_cast<uint32_t>(sizeof(settings)), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"challenge requirements", ChallengeRequirements},
    {"challenge settings", ChallengeSettings},
};

}  // namespace

std::span<const MiscKind> MiscKindsChallenge() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
