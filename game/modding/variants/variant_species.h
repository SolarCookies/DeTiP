#pragma once

// The species a custom variant's requirement is for (docs/native_fabric_variants.md 17.1): the one in `pinata` and the ones
// in `pinatas`, a mod's species as well as the game's. From the step `makeAssets` on (modding_features.h), when the registry
// has every tag; any thread.

#include <cstdint>
#include <string>
#include <vector>

#include "game/modding/variants/variant_read.h"

namespace detip::native::modding::variants {

// Their tags, each once; a name no species has goes to `unknown`, which may be null.
std::vector<int32_t> SpeciesOf(const Requirement& requirement, std::vector<std::string>* unknown = nullptr);
bool IsFor(const Requirement& requirement, int32_t species);

}  // namespace detip::native::modding::variants
