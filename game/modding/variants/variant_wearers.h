#pragma once

// The pinatas that are a mod's custom variant (docs/native_fabric_variants.md 6 and 7): which one each is, and which are
// changing into one. A pinata is known by its game id, which its save keeps, so nothing is added to the game's own
// structures: a save made with mods is the game's save with a part of the mods' beside it.
//
// The table is part of the game's state: a variant changes into no other. Without mods it is empty and every question below
// is answered at once.
//
// Threads: changes on the game's thread; VariantWornBy from any thread that draws.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/modding/variants/variant_read.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// The evolve type of a pinata changing into a custom variant, beside the game's 1 to 15 (its canEvolveType, and the type of
// its Evolve strategy). Both are saved, so a save made in mid change holds it; without its mod the change comes to nothing
// (VariantIsChanging answers no).
inline constexpr int32_t kEvolveTypeCustomVariant = 16;

// Declares the part of the save. Before the mods are read (modding_features.h, declare).
void VariantWearersDeclare();

// Once a loaded garden plays. One that came out of a crate while its mod was off and lives in the garden wherever it is
// (Traits::resident) moves in, as it would have then. The entries of its save whose pinata went while its mod was off, sold,
// packed or smashed, are forgotten: a new pinata of the species may get the number of one that is gone and would wear its
// variant. None are while one waits for its mod or for space (tags/tags_dormant.h), as nobody can tell its entry from one
// that is left over, but for those whose number another has already (variant_notes.h). What is forgotten may be given to the
// garden again (VariantFreed). Called each tick.
void VariantAfterLoad();

// The custom variant a pinata is, of a mod that is loaded; null for none.
const Requirement* VariantWornBy(const avatar::avatarInst_s* actor);
// The pinatas that are one now, wherever they are, by their ids, so in the same order in every run.
std::vector<avatar::avatarInst_s*> VariantWearers();
// Whether it is changing into one.
bool VariantIsChanging(const avatar::avatarInst_s* actor);

// It starts to change into the variant.
void VariantBegin(const avatar::avatarInst_s* actor, const Requirement& requirement);
// It is the variant from here on, and its look comes in; false when it was not changing.
bool VariantPutOn(avatar::avatarInst_s* actor);
// It is the variant at once, without a meal and a change; false for what is no pinata and for one that is a mod's already.
bool VariantPutOnGiven(avatar::avatarInst_s* actor, const Requirement& requirement);
// It is no custom variant any more, nor changing into one; also for one taken out of the game, whose id another may get. One
// whose mod is not loaded keeps its entry, whether other mods are on or none: it is forgotten once the garden is loaded again
// with a mod on (VariantAfterLoad), which gives the garden another chance.
void VariantTakeOff(const avatar::avatarInst_s* actor);
// A crate keeps its pinatas as messages and makes new ones of them, with new ids (pinataactor_dov2netsync.cpp): the variant's
// path as the message carries it, a character for each of its bytes and empty for none, and the pinata made from one. One
// whose mod is not loaded is packed as the plain pinata it is.
std::u16string VariantPacked(const avatar::avatarInst_s* actor);
void VariantUnpacked(avatar::avatarInst_s* actor, std::u16string_view packed);

// The variants the loaded save's pinatas are, whether their mods are there or not.
std::vector<std::string> VariantsInSave();
// What a recording's fingerprint takes of a pinata (game/replay/replay_fingerprint.h): its variant and whether it is still
// changing, the same number in every run; 0 for a pinata that is none.
uint32_t VariantFingerprint(const avatar::avatarInst_s* actor);

}  // namespace detip::native::modding::variants
