#pragma once

// The cursor's colours while it targets a mod's avatar (TiP/CursorColour, cursor_colour_component.cpp), as the cursor's own
// colours ask for them (game/cursor/cursor_colours.h).

#include <cstdint>

#include "game/cursor/cursor_colours.h"

namespace detip::native::modding::avatars {

struct TargetLook {
  cursor::CursorLook look;
  bool over_tools = false;  // shown over a tool's own colours too
};

// The look of the avatar a cursor targets: the game's own target, or with none the mod's avatar it's on (interact.h). Null
// for one without the component.
const TargetLook* LookOfTarget(const cursor::cursorInst_s* cursor, const avatar::avatarInst_s* target);

// Whether a look came, went or changed since this was last asked, so the cursor has to put its colours on again.
bool LooksChanged();

}  // namespace detip::native::modding::avatars
