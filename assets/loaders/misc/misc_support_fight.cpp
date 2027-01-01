// The misc loader's kinds of the fights' global settings (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/support/support_pinata_garden_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool FightGlobal(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  support::supportPinataFightGlobal_s fight{};
  fields.Read("winChances", fight.winChances);
  fields.Read("audienceRange", fight.audienceRange);
  fields.Read("loserDisappointChance", fight.loserDisappointChance);
  fields.Read("winnerFightChance", fight.winnerFightChance);
  fields.Read("giveUpShare", fight.giveUpShare);
  fields.Read("swapRange", fight.swapRange);
  fields.Read("standApartScale", fight.standApartScale);
  fields.Read("standApartBase", fight.standApartBase);
  for (uint32_t i = 0; i < support::kFightSkillLevels; ++i) {
    fields.Read(Fields::Item("levels", i, "wins"), fight.levels[i].wins);
    fields.Read(Fields::Item("levels", i, "ability"), fight.levels[i].ability);
    fields.Read(Fields::Item("levels", i, "accessory"), fight.levels[i].accessory);
  }
  return fields.Give(std::move(fight), sizeof(fight), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"fight global", FightGlobal},
};

}  // namespace

std::span<const MiscKind> MiscKindsSupportFight() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
