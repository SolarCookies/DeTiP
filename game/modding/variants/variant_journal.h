#pragma once

// The mods' custom variants in the journal (docs/native_fabric_variants.md 9): on the awards page a species that has any
// gets a fourth block after its three Variants squares, a cell for each of them, which shows its palette's colours once the
// player has made it. In the species' entry each has a page of its own after the game's, with what the pinata eats to become
// it. The game's own squares, stats and awards stay the game's.

#include <cstdint>

#include "game/modding/variants/variant_read.h"

namespace detip::native::ui {
struct uiXuiSourceCells_s;
}

namespace detip::native::modding::variants {

// The cells of a species, for the list to hand out with its last square's image (uiXuiSourceData_s); null for a species
// without custom variants. Good until the next call. The UI's thread.
const ui::uiXuiSourceCells_s* JournalCellsOf(int32_t species);

// How many pages of its own mods' variants a species' entry has, and the variant of one of them; null past the last.
uint32_t JournalPagesOf(int32_t species);
const Requirement* JournalPageVariant(int32_t species, uint32_t page);
// Whether that page's pinata is shown in its colours, not in greys as an unseen species is: the player has made it.
bool JournalPageKnown(const Requirement& variant);

}  // namespace detip::native::modding::variants
