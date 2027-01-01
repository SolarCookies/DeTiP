#pragma once

// rendermanager, native: what the render manager calls that has no native version yet, or whose declaration sits in a
// header this module cannot include (scene_pinata.h brings scene's own screen mask manager struct). Declared only, with
// the guest symbol each stands for; the signatures repeat the other declarations word for word.

#include <cstdint>

#include "game/rendermanager/rendermanager.h"
#include "ml/ml_types.h"

namespace detip::native::app {

// Me_24.ticks (0x82C34528): the game's tick count. Read inline. (As in avatar_pending.h.)
uint32_t appGetTickCount();

}  // namespace detip::native::app

namespace detip::native::game {

// gameThreadMsgPinataCheckPostbox() (sub_824DAED8, stage 1 game/game_session.cpp): the game thread's mail. (As in
// hook_pinata_pending.h.)
void gameThreadMsgPinataCheckPostbox();

}  // namespace detip::native::game

namespace detip::native::libcmt {

// rand() (sub_82AE0A28): the guest CRT's random number. (As in light_pending.h.)
int32_t rand();

}  // namespace detip::native::libcmt

namespace detip::native::render {

// D3DDevice_BlockUntilIdle(device): the GPU waited for. D3D_BlockOnFence(device, fence, 6, 0): the GPU waited for up to
// the fence. (Native in game/render/render_device.cpp, as render_device.h declares them.)
void renderDeviceBlockUntilIdle(gpu::D3DDevice* device);
void renderDeviceBlockOnFence(gpu::D3DDevice* device, uint32_t fence);

}  // namespace detip::native::render

namespace detip::native::scene {

// sceneGetScreenMaskManager(scene) (scene_pinata.h): the pinata workspace's screen mask manager (+0x8E0).
rendermanager::rendermanagerScreenMaskManager_s* sceneGetScreenMaskManager(app::appScene_s* scene);

// A scene's render manager's darkness tint (sceneRenderManagerWorkspace_s +14488, past its 12572 bytes into the scene):
// the tint and its scalars, two float4s. Read inline.
const ml::mlVec4* sceneRenderManagerGetDarknessTint(const sceneRenderManagerWorkspace_s* manager);

}  // namespace detip::native::scene

namespace detip::native::rendermanager {

// The passes a job runs (no stage 1 versions), native in rendermanager_thread_common.cpp:
// rendermanagerThreadCommonRenderDualShadowBufferingPass (sub_822581D8), ...CubeShadowBufferingPass (sub_82257E80),
// ...RegularShadowBufferingPass (sub_82258020), and renderJob5LightVolumesDofFog (sub_82258F30). The main pass's halves
// and the screen mask job are declared in rendermanager.h.
void rendermanagerThreadCommonRenderDualShadowBufferingPass(scene::sceneRenderManagerWorkspace_s* manager, uint32_t a, uint32_t b, rendermanagerGlobalState_s* data, uint32_t c);
void rendermanagerThreadCommonRenderCubeShadowBufferingPass(scene::sceneRenderManagerWorkspace_s* manager, uint32_t a, uint32_t b, rendermanagerGlobalState_s* data, uint32_t c);
void rendermanagerThreadCommonRenderRegularShadowBufferingPass(scene::sceneRenderManagerWorkspace_s* manager, uint32_t a, uint32_t b, rendermanagerGlobalState_s* data, uint32_t c);
void renderJob5LightVolumesDofFog(scene::sceneRenderManagerWorkspace_s* manager, uint32_t a, uint32_t b, app::appScene_s* scene, rendermanagerGlobalState_s* data, uint32_t c);

}  // namespace detip::native::rendermanager
