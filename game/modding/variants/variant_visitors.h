#pragma once

// The custom variants that come from a world instead of a meal (docs/native_fabric_variants.md 17.4): a world's visitors wear
// one, a trap catches one, and a garden may only ever have so many of each species. Who comes, and what for, is the world's;
// nothing here knows of a world.
//
// How many of each a garden was given is in its save (custom_variants_given). It counts at the catch, so one that is lost,
// sold or still in its crate has been given all the same. Only one that went while no mod was on is taken off the count again
// (VariantFreed): nobody can tell then whether its player sold it or lost it to a crate that doesn't know what it was.
//
// Threads: the game's thread.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// Declares the part of the save. Before the mods are read (modding_features.h, declare).
void VariantVisitorsDeclare();

// Whether a pinata of the species may still be this variant, a requirement's path: a loaded mod has it, it is for the species
// and the garden has not had all it may have.
bool VariantAllowed(std::string_view variant, int32_t species);
// The pinata is this variant from here on, with its name, its wildcard and all it has. False, with nothing changed, for no
// pinata, one that is a mod's variant already, and a variant that is not for its species.
bool VariantGiveTo(avatar::avatarInst_s* pinata, std::string_view variant);
// The pinata was caught: its variant counts as given to the garden. Nothing for one that is no mod's variant.
void VariantCaught(const avatar::avatarInst_s* pinata);
// One the garden was given went while no mod was on: the garden may have another. The species by its row (SpeciesRowOf).
// False when none was given.
bool VariantFreed(std::string_view variant, std::string_view species);

// The pinatas a crate is made of and sent off with from here to the end of the scope (supportPinataCrateSendInstantly) come
// from a mod's world: a trap whose time ran out has no pinata in it, only a species. They get the parts only an egg gives
// (pinatas/pinata_parts.h), and with a variant that is not empty they are it and count as caught. No value for the game's own
// places, where nothing is done.
class VariantForCrate {
 public:
  explicit VariantForCrate(std::optional<std::string> variant);
  ~VariantForCrate();
  VariantForCrate(const VariantForCrate&) = delete;
  VariantForCrate& operator=(const VariantForCrate&) = delete;
};
// From supportPinataCrateSendInstantly, for the pinata it made.
void VariantOfCrate(avatar::avatarInst_s* pinata);

}  // namespace detip::native::modding::variants
