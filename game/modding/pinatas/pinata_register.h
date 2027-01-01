#pragma once

// The mods' pinatas put into the game before it starts (docs/native_fabric_pinatas.md 5.3): a tag for each, then the assets
// the game would have for a species of its own, made from its base's or from what the class shares.

#include <string>
#include <vector>

#include "game/modding/pinatas/pinata_asset.h"
#include "game/tags/tags.h"

namespace detip::native::modding::pinatas {

// The tag of every pinata asset that passed its checks. One whose mod has no namespace, or whose name another of its mod has,
// is said and left out.
void AddTags(std::vector<tags::ModTag>& tags);

// The assets of every species with a tag. One that cannot be made is said: its tag stays, and the game takes it for a species
// it has no assets of, as it has 47 of its own.
void MakeAssets();

// The file a mod's species was made of; null for a tag that is none.
const Pinata* PinataOf(int32_t tag);
// The species of the game whose body a mod's species has, once the bodies are made; kNoTag before.
int32_t BodyOf(int32_t species);

}  // namespace detip::native::modding::pinatas
