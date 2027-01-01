#pragma once

// hook_pinata, native: what the project hooks call or set that has no native version yet, declared with the guest
// symbol each stands for.

#include <cstdint>

#include "game/marker/marker.h"  // marker::markerGetExecuteTable, markerTypeGetExecuteHandler
#include "game/marker/marker_types.h"
#include "game/rendermanager/rendermanager_thread/rendermanager_thread_pinata.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::debug {

// The project's build path (0x82BF4DE0, the engine's path word) and the word cleared when it changes (0x82C34FA4 +20).
// Read and written inline.
const char** debugGetProjectPath();
uint32_t* debugGetProjectPathChanged();

}  // namespace detip::native::debug

namespace detip::native::game {

// gameThreadMsgPinataCheckPostbox() (sub_824DAED8, stage 1 game/game_session.cpp): the game thread's mail.
void gameThreadMsgPinataCheckPostbox();

}  // namespace detip::native::game

namespace detip::native::hook {

// mePreTilingDraw() (sub_824F07F8, not decompiled in stage 1): the shadow buffers and the screen mask drawn before the
// tiled pass.
void mePreTilingDraw();

}  // namespace detip::native::hook

namespace detip::native::rendermanager {

// rendermanagerThreadPinataMultithreadInit(data) (sub_82534B68, not decompiled in stage 1: the render thread's device
// and job ring). rendermanagerThreadPinataCheckPostbox is native (rendermanager_thread_pinata.h).
void rendermanagerThreadPinataMultithreadInit(void* data);

}  // namespace detip::native::rendermanager

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12): 2 and on while a save is loaded. Read inline. (As in
// app_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise
