// The misc loader's kinds of the halos, meter zones and the wildcard params (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/entity/entity_body_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool Halo(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityBodyPinataHaloAsset_s halo;
  fields.Read("fxAid", halo.fxAid);
  fields.Read("cue", halo.cue);
  fields.Read("starsAid", halo.starsAid);
  return fields.Give(std::move(halo), sizeof(halo), out, problem);
}

bool MeterZones(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityBodyPinataMeterModeTable_s table;
  table.modes.resize(fields.Count("modes"));
  for (uint32_t i = 0; i < table.modes.size(); ++i) {
    fields.Read(Fields::Item("modes", i, "min"), table.modes[i].min);
    fields.Read(Fields::Item("modes", i, "max"), table.modes[i].max);
    fields.Read(Fields::Item("modes", i, "holdsEvents"), table.modes[i].holdsEvents);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(table)) + BytesOf(table.modes);
  return fields.Give(std::move(table), bytes, out, problem);
}

bool WildcardParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  entity::entityBodyPinataWildcardParams_s params{};
  fields.Read("sadEventTimeDivisor", params.sadEventTimeDivisor);
  fields.Read("valueBonus", params.valueBonus);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"halo", Halo},
    {"meter zones", MeterZones},
    {"wildcard params", WildcardParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsEntityBody() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
