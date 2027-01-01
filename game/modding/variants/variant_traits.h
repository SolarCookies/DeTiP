#pragma once

// What a custom variant is beside its colours (docs/native_fabric_variants.md 17): its size, its price, what leaves it alone,
// and what a pinata gets for good on the day it is given one. The game asks these where it asks the same of its own pinatas;
// for one that is no mod's variant every answer is the game's own, and without mods it is one test.
//
// Threads: the game's thread.

#include <cstdint>
#include <string>

#include "game/ml/ml_types.h"
#include "game/modding/variants/variant_read.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::pinatajuice {
struct pinatajuiceInst_s;
}

namespace detip::native::modding::variants {

// Whether this leaves the avatar alone, resident or visitor.
bool VariantImmune(const avatar::avatarInst_s* avatar, Immunity what);
// What the pinata's value is multiplied by, 1 for the game's own. It is worked out at each question and never stored, so it
// cannot grow and is gone with its mod.
float VariantPriceOf(const pinatajuice::pinatajuiceInst_s* juice);

// The pinata has just been given the variant: its name, its wildcard and its mark for the achievement, which are the game's
// own state of it from here on. Once for each pinata.
void VariantSettle(avatar::avatarInst_s* pinata, const Requirement& requirement);

// Its size is the avatar's model scale, which is 1 for every pinata of the game's. It is always set, never multiplied, and a
// save holds a 1 in its place, so a garden loaded without the mod has the pinata as the game made it.

// A frame: every variant has its size, also one that was just loaded or taken out of a crate, and a name its variant gave is
// shown whole where the game's boxes are too narrow for it (uiXuiTextKeepWhole).
void TickVariantTraits();
// The size of one that is no variant any more.
void VariantSizeEnd(avatar::avatarInst_s* pinata);
// An avatar that stands for the pinata in a room or a cutscene is as big as it.
void VariantSizeLike(avatar::avatarInst_s* shown, const avatar::avatarInst_s* pinata);
// Whether the avatar is a mod's variant of another size than its species', and the model scale a save has for any avatar.
bool VariantHasSize(const avatar::avatarInst_s* avatar);
ml::mlVec VariantSavedScale(const avatar::avatarInst_s* avatar);

// What a variant is worth, which wildcard it is and what it is marked as, for a test's log; empty for no variant.
std::string VariantNote(avatar::avatarInst_s* avatar);

}  // namespace detip::native::modding::variants
