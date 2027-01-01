// The misc loader's kinds of the avatar finder, the judge selection and the competition lobby (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <cstdint>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_params_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool AvatarFinderParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiAvatarFinderParams_s params{};
  fields.Read("closeDelay", params.closeDelay);
  fields.Read("markerArt", params.markerArt);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool JudgeSelectionParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiJudgeSelectionParams_s params{};
  fields.Read("finishDelay", params.finishDelay);
  fields.Read("pickTime", params.pickTime);
  fields.Read("pickTime2", params.pickTime2);
  fields.Aid("takenImage", params.takenImage);
  fields.Aid("defaultImage", params.defaultImage);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool CompetitionLobbyParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  ui::uiCompetitionLobbyData_s params{};
  fields.Read("wheelSeconds", params.wheelSeconds);
  for (uint32_t i = 0; i < ui::kCompetitionLobbyTypes; ++i) {
    fields.Read(Fields::Item("types", i, "hasTweak"), params.types[i].hasTweak);
    fields.Read(Fields::Item("types", i, "tweakLowest"), params.types[i].tweakLowest);
    fields.Read(Fields::Item("types", i, "tweakHighest"), params.types[i].tweakHighest);
  }
  for (uint32_t i = 0; i < ui::kLobbyImageCount; ++i) {
    fields.Aid("images", params.images[i], i);
  }
  fields.Read("locText", params.locText);
  fields.Read("placePoints", params.placePoints);
  for (uint32_t i = 0; i < ui::kCompetitionLobbyHolders; ++i) {
    fields.Aid(Fields::Item("holders", i, "image"), params.holders[i].image);
    fields.Read(Fields::Item("holders", i, "rgba"), params.holders[i].rgba);
    fields.Read(Fields::Item("holders", i, "strokeWidth"), params.holders[i].strokeWidth);
  }
  for (uint32_t i = 0; i < ui::kCompetitionLobbyJudges; ++i) {
    fields.Read(Fields::Item("judges", i, "textAid"), params.judges[i].textAid);
    fields.Aid(Fields::Item("judges", i, "tagGroupAid"), params.judges[i].tagGroupAid);
  }
  ui::uiCompetitionRandomConfig_s& random = params.randomConfig;
  fields.Read(Fields::Item("randomConfig", 0, "valueLow"), random.valueLow);
  fields.Read(Fields::Item("randomConfig", 0, "valueHigh"), random.valueHigh);
  fields.Read(Fields::Item("randomConfig", 0, "accessoryNoneChance"), random.accessoryNoneChance);
  fields.Read(Fields::Item("randomConfig", 0, "variantNoneChance"), random.variantNoneChance);
  fields.Read(Fields::Item("randomConfig", 0, "ranges"), random.ranges);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"ui avatar finder params", AvatarFinderParams},
    {"ui judge selection params", JudgeSelectionParams},
    {"ui competition lobby params", CompetitionLobbyParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsUiCompetition() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
