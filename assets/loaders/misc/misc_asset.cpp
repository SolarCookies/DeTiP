// The misc loader's kinds of the generic runs of floats, words and texts (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <format>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/asset/asset_misc_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

// The requirement names the achievements read (kAchievementCount, game/entity/.../entity_scenecontrol_pinata_achievements_types.h).
constexpr size_t kAchievementNames = 50;

bool Floats(Fields& fields, const char* name, size_t least, Loaded& out, std::string* problem) {
  asset::assetMiscFloats_s floats;
  fields.Read(name, floats.values);
  if (floats.values.size() < least) {
    fields.Refuse(std::format("its {} has {} values, the game reads {}", name, floats.values.size(), least));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(floats)) + BytesOf(floats.values);
  return fields.Give(std::move(floats), bytes, out, problem);
}

bool GardenGlobalEffects(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  return Floats(fields, "effects", 0, out, problem);
}

bool DayCurve(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  constexpr size_t kCurveKeys = 24;
  return Floats(fields, "keys", kCurveKeys, out, problem);
}

bool Words(Fields& fields, const char* name, Loaded& out, std::string* problem) {
  asset::assetMiscWords_s words;
  fields.Read(name, words.values);
  const uint32_t bytes = static_cast<uint32_t>(sizeof(words)) + BytesOf(words.values);
  return fields.Give(std::move(words), bytes, out, problem);
}

bool MeetResponses(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  constexpr size_t kResponses = 80;
  asset::assetMiscWords_s words;
  fields.Read("responses", words.values);
  if (words.values.size() < kResponses) {
    fields.Refuse(std::format("it has {} responses, the game reads {}", words.values.size(), kResponses));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(words)) + BytesOf(words.values);
  return fields.Give(std::move(words), bytes, out, problem);
}

bool ExperienceBar(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  return Words(fields, "wedgesPerLevel", out, problem);
}

bool MeetInvestigate(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  return Words(fields, "masks", out, problem);
}

bool Chances(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  asset::assetMiscFloats_s chances;
  fields.Read("chances", chances.values);
  const uint32_t bytes = static_cast<uint32_t>(sizeof(chances)) + BytesOf(chances.values);
  return fields.Give(std::move(chances), bytes, out, problem);
}

bool AlertSubjectLineParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  constexpr size_t kDelays = 2;
  asset::assetMiscFloats_s delays;
  fields.Read("delays", delays.values);
  if (delays.values.size() < kDelays) {
    fields.Refuse(std::format("it has {} delays, the subject line reads {}", delays.values.size(), kDelays));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(delays)) + records::BytesOf(delays.values);
  return fields.Give(std::move(delays), bytes, out, problem);
}

bool AchievementsList(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  asset::assetMiscTexts_s list;
  list.values.resize(fields.Count("names"));
  for (uint32_t i = 0; i < list.values.size(); ++i) {
    fields.Read(Fields::Item("names", i, "name"), list.values[i]);
  }
  if (list.values.size() < kAchievementNames) {
    fields.Refuse(std::format("it has {} names, the game reads {}", list.values.size(), kAchievementNames));
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(list) + list.values.size() * sizeof(std::string));
  return fields.Give(std::move(list), bytes, out, problem);
}

constexpr MiscKind kKinds[] = {
    {"garden global effects", GardenGlobalEffects},
    {"day curve", DayCurve},
    {"meet responses", MeetResponses},
    {"meet investigate", MeetInvestigate},
    {"experience bar", ExperienceBar},
    {"anger weights", Chances},
    {"taunt table", Chances},
    {"fight watered", Chances},
    {"alert subject line params", AlertSubjectLineParams},
    {"achievements list", AchievementsList},
};

}  // namespace

std::span<const MiscKind> MiscKindsAsset() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
