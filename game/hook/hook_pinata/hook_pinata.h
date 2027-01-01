#pragma once

// hook_pinata, native (stage 2): the pinata project's start up hooks (stage 1 game/hook/hook_pinata): the sundry tables
// set up between loading screen updates, the debug hook table filled with the pinata game's functions, and what runs
// after a scene's objects are made.

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::hook {

void meInitSundry();
void mePostObjMake(app::appScene_s* scene);

}  // namespace detip::native::hook

namespace detip::native::debug {

// debugHookProjectInit() (in debug, where app_main_guide.cpp calls it).
void debugHookProjectInit();

}  // namespace detip::native::debug
