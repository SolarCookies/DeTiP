#pragma once

// cheats, native only: each group's garden frame, called by cheatsGardenTick (cheats.cpp) in this order. A group whose
// cheats only decide at the game's own points leaves its frame empty.

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::cheats {

void cheatsShopsGardenTick(garden::gardenMain_s* gardenMain);
void cheatsPlayerGardenTick(garden::gardenMain_s* gardenMain);
void cheatsCutscenesGardenTick(garden::gardenMain_s* gardenMain);
void cheatsPinatasGardenTick(garden::gardenMain_s* gardenMain);
void cheatsUiGardenTick(garden::gardenMain_s* gardenMain);
void cheatsGardenGardenTick(garden::gardenMain_s* gardenMain);
void cheatsMovementGardenTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::cheats
