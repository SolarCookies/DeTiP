#pragma once

// What the names in a mod's file stand for in the game (docs/native_fabric_pinatas.md 5.1): the tags and tag groups its
// fields name, and the nearest name there is for one that is misspelt.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::modding::things {

std::string Lowered(std::string_view text);
std::string_view WithoutPrefix(std::string_view text, std::string_view prefix);

// The one of `names` a misspelt name is closest to, empty when none is near.
std::string Nearest(std::string_view name, std::span<const std::string> names);
// ". Did you mean \"worm\"?" for the nearest, empty when there is none.
std::string DidYouMean(std::string_view name, std::span<const std::string> names);

// Whether a name is written as a mod's ("demopinata:Animal_glowworm").
bool IsModsName(std::string_view name);

// Any tag by its name: the game's "Animal_worm", a mod's "demopinata:Animal_glowworm". kNoTag for none. A mod's tags are
// there once the registry is frozen.
int32_t TagNamed(std::string_view name);

// The game's tag of a class by its short name ("worm") or its whole one ("Animal_worm"), whatever its case, with or without
// "tip:". kNoTag for none.
int32_t GameTagNamed(int32_t tagClass, std::string_view name);
// The short names of a class's tags that have a record, for DidYouMean.
std::vector<std::string> GameNamesOf(int32_t tagClass);

// The name of a tag group's asset by the part of it after "aid_taggroup_pinata_" ("basic_animal_worm") or after
// "aid_taggroup_", as the old mods' files have it. Empty when there is none.
std::string TagGroupNamed(std::string_view name);

// The tag group that stands for one tag alone, by the part of its asset's name after "aid_taggroup_pinata_":
// "basic_animal_worm", "basic_avatar_home_worm". The game's tags have one where something asks for them; a mod's have one when
// its maker makes it (ThingMaker::MakeOwnGroup).
std::string OwnGroupOf(int32_t tag);

}  // namespace detip::native::modding::things
