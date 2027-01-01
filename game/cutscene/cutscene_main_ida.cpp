// cutscene_main_ida, native: a scene's cutscenes ticked each frame (retail 0x821F8B80, never decompiled in stage 1
// game/cutscene/cutscene_main.cpp, so converted straight from the IDB).

#include "game/cutscene/cutscene_main_ida.h"

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam_types.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_pending.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/scene/scene_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cutscene {

namespace {

// The camera overlay's position is read interpolated.
constexpr int32_t kInterpolate = 1;

// A cutscene to start again names its aid ("aid_..."): the first four bytes of the push tag.
bool HasPushTag(const cutsceneMainWorkspace_s* ws) {
  return std::memcmp(ws->pushTag, "aid_", 4) == 0;
}

}  // namespace

// sceneCutsceneTick(ws): the scene's cutscenes moved on by the scene's step (none while its time stands still). With a
// cutscene playing: a kill asked for kills them all; otherwise a cutscene to start again replaces the top one (the
// played length counted), the cutscene clock moves on, the top cutscene ticks on the cutscene camera, and the camera
// overlay (looping over its length) moves the camera by its offset at the overlay's time. With none playing, the camera
// overlay is closed.
void sceneCutsceneTick(cutsceneMainWorkspace_s* ws) {
  float step = 0.0f;
  const app::appScene_s* const scene = ws->scene;
  if (scene->timer.pauseTimer <= 0.0f) {
    step = scene->timer.scale * app::appGetDeltaTick();
  }
  if (ws->activeScene > -1) {
    if (ws->killRequest != 0) {
      cutsceneMainKill(ws);
      ws->killRequest = 0;
      return;
    }
    if (HasPushTag(ws)) {
      const cutsceneStackNode_s* const top = ws->stack[ws->activeScene];
      const float pushed = top->duration + ws->pushedTime;
      ws->pushedTime += top->duration;
      ws->time = pushed;
      meCutsceneMainReset(ws);
      sceneCutscenePush(ws, ws->pushTag, ws->pushOption);
    }
    const int32_t active = ws->activeScene;
    const float time = ws->time + step;
    ws->timePrevious = ws->time;
    ws->time = time;
    cutsceneInstTick(ws->stack[active], &ws->camera, step);
    // The overlay is a cutscene: its first camera's position moves the camera, looping over the cutscene's length.
    const db::dbCutscene_s* const overlay = ws->cameraOverlay;
    if (overlay != nullptr) {
      const float value = ws->cameraOverlayValue + step;
      ws->cameraOverlayValue += step;
      if (value >= overlay->duration) {
        ws->cameraOverlayValue = value - overlay->duration;
      }
      ml::mlVec offset;
      db::dbCameraGetPositionAtTime(&overlay->cameras[0].camera, ws->cameraOverlayValue, &offset, kInterpolate);
      ws->camera.pos += offset;
    }
    return;
  }
  if (ws->cameraOverlay != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(ws->cameraOverlay));
    ws->cameraOverlay = nullptr;
  }
}
DETIP_NATIVE(sub_821F8B80, sceneCutsceneTick);

}  // namespace detip::native::cutscene
