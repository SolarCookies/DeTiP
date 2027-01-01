#pragma once

// The game's species a pinata asset can name (docs/native_fabric_pinatas.md 5.1 and 5.7). The names every asset's fields can
// have are in things/thing_names.h.

#include <cstdint>
#include <string>
#include <string_view>

#include "game/modding/things/thing_asset.h"

namespace detip::native::modding::pinatas {

// A species of the game a mod's can start from or have the model of, by its short name ("worm") or its whole one
// ("Animal_worm"). kNoTag with the reason in *why for a name that is none, and for a species that cannot be one (5.7). `field`
// is the asset's field that names it.
int32_t GameSpeciesOf(const things::ThingClass& animals, std::string_view field, std::string_view name, std::string* why);

}  // namespace detip::native::modding::pinatas
