#pragma once

// Palette graphs (docs/native_fabric_variants.md 5): what a palette's own graph, or any other script, does to the colours
// of one pinata that wears it. The graph hears "tip.palette_tick" each frame for each of its pinatas and answers with
// tip.set_palette_colour and tip.set_pattern_modifier; the pinata is then drawn in a look of its own.
//
// Looks only: nothing here is saved or reaches the simulation. The seconds a graph is told are the game's, which a
// recording holds, so a replay shows the same colours in the same frame.
//
// Threads: all of it on the game's thread but ChangedLookOf, from any thread that draws.

#include <memory>

#include "game/modding/variants/variant_read.h"
#include "render/models/pattern_look.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// The event, the functions and the enum, in "tip". Before the mods are read.
void DeclarePalettes();
// A frame: the graphs told, and the looks they changed made.
void TickPalettes(float seconds);
// The pinata's own changed look of the requirement it wears; null when nothing changed it.
std::shared_ptr<const render::models::PatternLook> ChangedLookOf(const avatar::avatarInst_s* inst, const Requirement& requirement);

}  // namespace detip::native::modding::variants
