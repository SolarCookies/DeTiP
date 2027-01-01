// support_fxnextgen, native: quick ways to run an effect asset in a scene: at a position, at a position with a rotation
// and a scale, and the emitter of the last run told to stop quickly.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/fx/fx.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_support.h"

namespace detip::native::support {

namespace {

constexpr int32_t kNoHandle = -1;

}  // namespace

// supportFxNextGenQuickPos(scene, aid, pos): the asset run at pos (no rotation) with the shared op code runtime; the
// emitter it made, if any, is marked to be deleted when done and forgotten.
void supportFxNextGenQuickPos(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos) {
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  runTime->wp = *pos;
  runTime->pyr = {};
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  fx::fxNextGenSceneExecAsset(workspace, aid, runTime);
  const int32_t handle = workspace->lastHandle;
  workspace->lastHandle = kNoHandle;
  if (handle != kNoHandle) {
    core::FlagEmitterDeleteWhenDone(workspace, handle);
  }
}
DETIP_NATIVE(sub_8228C2D8, supportFxNextGenQuickPos);

// supportFxNextGenQuickPosRotScale(scene, aid, pos, rot, scale): the asset run at pos with a rotation and a scale; the
// emitter it made, if any, is marked to be deleted when done. Returns the run's handle (-1 for none).
int32_t supportFxNextGenQuickPosRotScale(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale) {
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->flags = avatar::kRunTimeHasWp;
  runTime->wp = *pos;
  runTime->pyr.p = rot->p;
  runTime->pyr.y = rot->y;
  runTime->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
  runTime->pyr.r = rot->r;
  runTime->scale = scale;
  const int32_t handle = fx::fxNextGenSceneExecAsset(workspace, aid, runTime);
  if (handle != kNoHandle) {
    core::FlagEmitterDeleteWhenDone(workspace, handle);
  }
  return handle;
}
DETIP_NATIVE(sub_8228C390, supportFxNextGenQuickPosRotScale);

// supportFxNextGenIfMadeThenSetEmitterQuick(scene, time): when the last asset run made an emitter, it is marked to be
// deleted when done and, for a time above 0, given it as its life. The handle is forgotten either way. 1 when there
// was one, else 0.
int32_t supportFxNextGenIfMadeThenSetEmitterQuick(app::appScene_s* scene, float time) {
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  const int32_t handle = workspace->lastHandle;
  workspace->lastHandle = kNoHandle;
  if (handle == kNoHandle) {
    return 0;
  }
  fx::fxNextGenEmitter_s* emitter = fx::EmitterInSlot(workspace, handle);
  emitter->flags |= fx::kEmitterDeleteWhenDone;
  if (time > 0.0f) {
    emitter->life = time;
  }
  return 1;
}
DETIP_NATIVE(sub_8228C448, supportFxNextGenIfMadeThenSetEmitterQuick);

}  // namespace detip::native::support
