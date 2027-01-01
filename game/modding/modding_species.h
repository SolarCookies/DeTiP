#pragma once

// The pinata species as mods name them (docs/native_fabric.md, The game's tables): the table TiP/Pinatas, whose rows an
// asset names a species by ("worm"), and the tag such a name stands for. A mod's species has a row too, named by its mod's
// namespace and its own name ("demopinata_glowworm"), so it is the same whatever other mods there are.

#include <cstdint>
#include <string>
#include <string_view>

namespace detip::native::modding {

void DeclareSpecies();
// Its rows are made again: the game's names for the species come with a world, in its language.
void SpeciesWorldEntered(std::string_view world);

// The tag of the species a name in an asset stands for, whatever its case, tags::kNoTag for none:
//   worm, Animal_worm                     one of the game's
//   moose                                 the same for its late ones, zz1moose
//   demopinata_glowworm                   a mod's, as its row is named
//   demopinata:glowworm, demopinata:Animal_glowworm, glowworm
//                                         a mod's; the last only while one mod has it and the game does not
// From the step `makeAssets` on (modding_features.h), when the registry has every tag.
int32_t SpeciesTagOf(std::string_view name);
// The row a species has in TiP/Pinatas.
std::string SpeciesRowOf(int32_t tag);

}  // namespace detip::native::modding
