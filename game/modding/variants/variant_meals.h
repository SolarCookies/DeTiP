#pragma once

// What a pinata eats to become a mod's custom variant (docs/native_fabric_variants.md 6.2, 6.3 and 6.6): whether a meal
// starts the change, and what the mods' requirements change of the game's own: an item added to a species' diet, one it
// eats only when the player feeds it, and one in the place of what makes one of the game's variants.
//
// The changed requirements of the game are assets of their own, made from the installed ones, which the game opens in their
// place (VariantProgramFor); the installed ones stay as they are.
//
// Everything is worked out once, as the mods' assets are made; without a requirement each question is answered at once.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/modding/variants/variant_read.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// Works out the loaded requirements' items and makes the changed requirements. After VariantAssetsRead.
void VariantMealsRead();

// The custom variant a pinata becomes by eating `food`: of its species' requirements the first in load order that asks for
// it. Null for none, and for a pinata that cannot change: one that is no resident, a variant already or not free to act.
const Requirement* VariantOfMeal(avatar::avatarInst_s* actor, const avatar::avatarInst_s* food);
// A species' variants that come of eating, in load order.
std::vector<const Requirement*> VariantsOfSpecies(int32_t species);
// Whether a tag is what any of a species' requirements asks for.
bool IsVariantItemOf(int32_t species, int32_t food);
// Whether a species eats a food only when the player feeds it.
bool EatenOnlyWhenFed(int32_t species, int32_t food);

// The requirement asset the game opens in the place of the one of this name; null to open that one.
const char* VariantProgramFor(std::string_view asset);
// The text asset whose lines are shown for a requirement asset's in the place of this one's; null to show that one's.
const char* VariantTextsFor(std::string_view asset);

// What the journal's page of one of VariantsOfSpecies shows: a requirement asset that says how a pinata becomes it, as the
// game's own say it of its three, and the text asset with its words, empty when there are none.
struct VariantPage {
  std::string program;
  std::string texts;
};
// Null when it could not be made.
const VariantPage* VariantPageOf(const Requirement& requirement);

}  // namespace detip::native::modding::variants
