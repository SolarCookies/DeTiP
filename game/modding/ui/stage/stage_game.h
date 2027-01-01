#pragma once

// The game's stages for the mods' windows (fabric/ui/stage.h): a model or an effect of the installed game (or of a mod's)
// drawn by the game's own renderer, each into a picture of its own in the game's open frame (docs/native_fabric_ui.md,
// Viewports). Nothing of the world is touched: what a stage has is never in a scene of the game's, and the workspaces its
// draws read are lent and given back (stage_view.h). The game thread, between a frame's begin and its end.

#include <memory>

#include "fabric/ui/stage.h"

namespace detip::native::modding::ui {

std::unique_ptr<fabric::ui::Stage> MakeStage();

}  // namespace detip::native::modding::ui
