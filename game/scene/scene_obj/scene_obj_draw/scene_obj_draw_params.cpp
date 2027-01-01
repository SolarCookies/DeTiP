// scene_obj_draw_params, native: the fields of the draw params, of the render state they carry and of the object's
// captured thread state, which the original reads inline; declared by the modules that read them.

#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"

#include "game/avatar/avatar_types.h"
#include "game/rendermanager/rendermanager.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

namespace {

const rendermanager::rendermanagerGlobalState_s& StateOf(const sceneObjDrawView_s* view) {
  return *reinterpret_cast<const rendermanager::rendermanagerGlobalState_s*>(view);
}

const avatar::avatarThreadState_s& ThreadStateOf(const sceneObjDrawLight_s* light) {
  return *reinterpret_cast<const avatar::avatarThreadState_s*>(light);
}

}  // namespace

uint32_t sceneObjDrawParamsGetPass(const sceneObjDrawParams_s* params) { return params->pass; }
uint32_t sceneObjDrawParamsGetFlags(const sceneObjDrawParams_s* params) { return params->pass; }
int32_t sceneObjDrawParamsGetMode(const sceneObjDrawParams_s* params) { return params->mode; }
uint32_t sceneObjDrawParamsGetVisibilityIndex(const sceneObjDrawParams_s* params) { return params->view; }
const sceneObjDrawView_s* sceneObjDrawParamsGetView(const sceneObjDrawParams_s* params) { return params->state; }
const sceneObjDrawLight_s* sceneObjDrawParamsGetLight(const sceneObjDrawParams_s* params) { return params->light; }
uint32_t sceneObjDrawParamsGetFrame(const sceneObjDrawParams_s* params) { return StateOf(params->state).tick; }

// avatarIsVisible takes the draw params as the view it reads these two from: the view's index (+0) and the pass mode
// (+8), whose sum picks an avatar's cull plane slot.
uint32_t sceneObjDrawViewGetIndex(const sceneObjDrawView_s* view) { return reinterpret_cast<const sceneObjDrawParams_s*>(view)->view; }
uint32_t sceneObjDrawViewGetCamera(const sceneObjDrawView_s* view) { return static_cast<uint32_t>(reinterpret_cast<const sceneObjDrawParams_s*>(view)->mode); }

const ml::mlMtx44* sceneObjDrawViewGetMatrices(const sceneObjDrawView_s* view) { return StateOf(view).matrices; }
const ml::mlVec* sceneObjDrawViewGetCameraPos(const sceneObjDrawView_s* view) { return &StateOf(view).cameraPosition; }
float sceneObjDrawViewGetAspect(const sceneObjDrawView_s* view) { return StateOf(view).aspect; }
float sceneObjDrawViewGetFov(const sceneObjDrawView_s* view) { return StateOf(view).screenDist; }
const void* sceneObjDrawViewGetViewport(const sceneObjDrawView_s* view) { return StateOf(view).viewport; }
uint32_t sceneObjDrawViewGetFrame(const sceneObjDrawView_s* view) { return StateOf(view).tick; }
uint32_t sceneObjDrawViewGetPoseBuffer(const sceneObjDrawView_s* view) { return static_cast<uint32_t>(StateOf(view).poseBuffer); }
uint32_t sceneObjDrawViewGetMembranesPaused(const sceneObjDrawView_s* view) { return StateOf(view).membranesPaused; }

const ml::mlMtx44* sceneObjDrawLightGetBasis(const sceneObjDrawLight_s* light) { return &ThreadStateOf(light).basis; }
const ml::mlVec* sceneObjDrawLightGetEye(const sceneObjDrawLight_s* light) { return &ThreadStateOf(light).position; }
const ml::mlVec* sceneObjDrawLightGetGravity(const sceneObjDrawLight_s* light) { return &ThreadStateOf(light).scale; }
uint32_t sceneObjDrawLightGetUseOpaqueDithering(const sceneObjDrawLight_s* light) { return static_cast<uint32_t>(ThreadStateOf(light).useOpaqueDithering); }
float sceneObjDrawLightGetTime(const sceneObjDrawLight_s* light) { return ThreadStateOf(light).secs; }

// The colour as a word with red in the high byte.
uint32_t sceneObjDrawLightGetColour(const sceneObjDrawLight_s* light) {
  const ml::mlColour_s& colour = ThreadStateOf(light).colour;
  return static_cast<uint32_t>(colour.r) << 24 | static_cast<uint32_t>(colour.g) << 16 | static_cast<uint32_t>(colour.b) << 8 | colour.a;
}

}  // namespace detip::native::scene
