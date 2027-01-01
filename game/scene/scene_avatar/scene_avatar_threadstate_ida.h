#pragma once

// scene avatar thread state (from the IDB), native (stage 2): sceneAvatarThreadStateCapture (retail 0x8225D6D0, never
// decompiled in stage 1 game/scene/scene_avatar/scene_avatar_threadstate.cpp, converted straight from the IDB).

#include <cstdint>

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (sceneMainWorkspace_s)

// Me_24.ticks (0x82C34528): the game's tick count. Read inline. (As in avatar_pending.h.)
uint32_t appGetTickCount();

}  // namespace detip::native::app

namespace detip::native::scene {

void sceneAvatarThreadStateCapture(app::appScene_s* scene);

}  // namespace detip::native::scene
