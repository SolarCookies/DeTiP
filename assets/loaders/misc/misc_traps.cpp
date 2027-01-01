// The misc loader's kinds of the traps params (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/traps_manager/traps_manager_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool TrapsParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  traps::trapsManagerParams_s params{};
  for (uint32_t i = 0; i < traps::kTrapsAllowanceCount; ++i) {
    fields.Read(Fields::Item("allowance", i, "level"), params.allowance[i].level);
    fields.Read(Fields::Item("allowance", i, "traps"), params.allowance[i].traps);
  }
  fields.Read("scarabTimeOut", params.scarabTimeOut);
  fields.Read("trapChance", params.trapChance);
  fields.Read("escapeTableAid", params.escapeTableAid);
  fields.Read("expiryTimeMin", params.expiryTimeMin);
  fields.Read("expiryTimeMax", params.expiryTimeMax);
  fields.Read("expiryCatchChance", params.expiryCatchChance);
  fields.Read("baitBonus", params.baitBonus);
  fields.Read("autoTrapTableAid", params.autoTrapTableAid);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"traps params", TrapsParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsTraps() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
