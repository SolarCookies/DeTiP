#pragma once

// app main (from the IDB), native: the game's frame, which main_ReleaseNotOptBuild's loop (game/anim/anim_table_ida.cpp)
// runs until the app's tick returns 0: appMainTickPreDraw (retail 0x821C91C0), then appMainDraw (0x821C8E78) with the
// draw of the scenes inside it, meRender (0x821C8C28). Stage 1 hooked all three and never decompiled them, so they are
// converted straight from the IDB. Below them, what the frame calls that is not native yet.

#include <cstdint>

namespace detip::native::app {

struct appScene_s;

// appMainTickPreDraw() (sub_821C91C0): the frame's tick: the frame clock measured and the app's tick counter stepped
// (with its delayed calls), the pads, the asset bundles and packages, the sound, the files, the memory system, the game
// ids and the system notifications ticked, then the app (meTick: the scenes ticked and post ticked), each loaded
// scene's lighting applied to the active one and the pre draw callback. Returns what meTick returned: 0 ends the loop.
int32_t appMainTickPreDraw();

// appMainDraw() (sub_821C8E78): the frame's draw, when a scene is active: the models killed two frames ago freed, the
// asset manager and the font cache ticked, the camera brought up to date, the active scene's avatars sorted and its
// render list built, its shadows updated, its controllers' pre tiling draws, the XUI scenes drawn offscreen, then the
// frame begun (cleared unless a sky dome draws over it), the scenes drawn (meRender), the ui's orthographic camera,
// the scenes' post draw and the frame presented.
void appMainDraw();

// meRender() (sub_821C8C28): the scenes drawn between the frame's begin and its present: the viewport fitted to the
// views, the 3D pass of every drawn scene, the 3D part of the frame ended (videoMainFinishTiling), the 2D pass and the
// controllers' post tiling draws, then the camera's letterbox.
void meRender();

}  // namespace detip::native::app

// ---------------------------------------------------------------------------------------------------------------------
// What the frame calls that is not native yet. Each is part of a layer the native program's own code replaces (the render manager
// and the lighting by the renderer, the USB camera by nothing) and is listed in data/detip/native_replaced.json or
// will be; until then each is a link stub.
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::ds {

struct dsLinkedListNode_s;

}  // namespace detip::native::ds

namespace detip::native::scene {

struct sceneRenderManagerWorkspace_s;

// sceneApplyLightingParams(scene) (sub_82261DC8): the scene's lighting parameters made the ones the next draw uses.
void sceneApplyLightingParams(app::appScene_s* scene);

// sceneObjDrawShadowUpdate(scene) (sub_82264AE0): the shadow casters of the drawn scene gathered for the frame's shadow
// buffers.
void sceneObjDrawShadowUpdate(app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::render {

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU. (As
// in db_pending.h.)
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

}  // namespace detip::native::render

namespace detip::native::rendermanager {

// rendermanagerSystemCommonGenerateRenderList(manager, scene, sceneList, cameraList, view) (sub_82256D08): the view's
// draw list of this tick's parity built: the camera list's objects (sorted by distance and tested against the frustum)
// first, then the scene's list (sceneMainWorkspace_s +0x668). Jobs 3 and 4 (the main pass's halves) draw it.
void rendermanagerSystemCommonGenerateRenderList(scene::sceneRenderManagerWorkspace_s* manager, app::appScene_s* scene, ds::dsLinkedListNode_s* sceneList, ds::dsLinkedListNode_s* cameraList, uint32_t view);

}  // namespace detip::native::rendermanager

namespace detip::native::cam {

// camMainPostDrawLetterbox() (sub_821F0910): the letterbox bars drawn over the frame when the camera's aspect is not
// the display's. (Native in game/cam/cam_main.cpp, as cam.h.)
void camMainPostDrawLetterbox();

}  // namespace detip::native::cam
