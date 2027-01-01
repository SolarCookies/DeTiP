#pragma once

// The avatars that stand for a pinata somewhere else than the garden (docs/native_fabric_variants.md 4.6): the ones the
// menus show, the residents asleep in their house, the couple of a romance cutscene and the competitors. Each has a model of
// its own, and the game hands it the pinata's colours by number; here it is handed the look a mod gives the pinata.
//
// Looks only: a stand in is no custom variant, is not saved and is no part of a recording's fingerprint. Without mods every
// call is answered at once.
//
// Threads: changes on the game's thread, StandInOf from any thread that draws.

#include <cstdint>
#include <optional>

#include "game/modding/variants/variant_read.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// `shown` stands for the pinata, or for what that one stands for, and is drawn in the look it has at this moment, in the
// colours its palette's graph gives it from then on.
void StandInFor(const avatar::avatarInst_s* shown, const avatar::avatarInst_s* pinata);
// It shows the variant of its species with this number among the game's colours, negative for its resident's own colours.
void StandInForColour(const avatar::avatarInst_s* shown, int32_t species, int32_t colour);
// It shows this look.
void StandInForLook(const avatar::avatarInst_s* shown, const Requirement& look);
// It stands for none any more; also for an avatar that never did.
void StandInEnd(const avatar::avatarInst_s* shown);

struct StandIn {
  const Requirement* requirement = nullptr;       // null for the game's own colours
  const avatar::avatarInst_s* pinata = nullptr;  // the one it stands for, which may be gone by now; null for one shown by number
};
// What an avatar stands for; none for one that stands for none.
std::optional<StandIn> StandInOf(const avatar::avatarInst_s* inst);

// A competitor is made from its entry in the lobby, which has the variant as a number. A mod's look takes a number above the
// game's own, good for this run and this set of mods.

// The number of the look a pinata has, `colour` being its variant among the game's.
int32_t EntryNumberOf(const avatar::avatarInst_s* pinata, int32_t colour);
// The number the game is to know it by: `number` itself, and -1, its own colours, for a mod's.
int32_t GameColourOf(int32_t number);
// The avatar made from an entry shows the entry's look.
void StandInForEntry(const avatar::avatarInst_s* shown, int32_t species, int32_t number);

}  // namespace detip::native::modding::variants
