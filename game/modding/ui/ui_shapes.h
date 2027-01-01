#pragma once

// How the mods' windows edit what the game's own types of asset keep as JSON (fabric/ui/shapes.h): a strategy's steps,
// conditions and interrupts (docs/native_fabric_strategies.md 4), a pinata's worth, requirements, diet, groups and stats
// (docs/native_fabric_pinatas.md 5.1), and the names the game has for what they name.

namespace detip::native::modding::ui {

// Before the windows are first drawn.
void DeclareShapes();

}  // namespace detip::native::modding::ui
