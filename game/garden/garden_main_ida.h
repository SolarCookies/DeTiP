#pragma once

// garden main (from the IDB), native (stage 2): gardenMainGetGardenScene (retail 0x824E1120, never decompiled in stage
// 1 game/garden/garden_main.cpp, converted straight from the IDB).

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (stage 1 game/app)

}  // namespace detip::native::app

namespace detip::native::garden {

app::appScene_s* gardenMainGetGardenScene();

}  // namespace detip::native::garden
