// light_shadow_render, native: the sun's dual shadow buffers set up and drawn (lightShadowInit, 0x8222BD50, and
// lightShadowShadowBufferDualRender, 0x8222B550, converted from the IDB; stage 1 left both to the GPU layer), and the
// small state of the shadow casters other modules reach.
//
// On the console the buffers were two 1344 x 1344 depth textures in one block and a depth surface resolved into them.
// Natively they are the renderer's kSunShadow0 and kSunShadow1 targets, cleared by the frame script, so the set up
// makes none and the render only turns to the pass of the buffer it draws (renderCommandBufferNextPass).

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_model_types.h"
#include "game/light/light.h"
#include "game/light/light_pending.h"
#include "game/ml/ml_mtx.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph.h"
#include "game/thread/thread.h"
#include "ml/ml_isect.h"

namespace detip::native::light {

namespace {

// Each buffer's size in pixels.
constexpr float kShadowBufferSize = 1344.0f;

// sceneObjDrawParams_s.mode in the shadow passes.
constexpr int32_t kDrawParamsShadow = 2;

// The draw modes and cull modes the buffers are drawn with and left at.
constexpr int32_t kDrawModeShadowDepth = 9;
constexpr int32_t kDrawModeDefault = 0;
constexpr int32_t kCullModeShadow = 1;
constexpr int32_t kCullModeDefault = 0;

// The switch a model's shadow only parts hang on. It is set in the model's switch overlay (glModelSwitchOverlayBegin),
// not in the model, so the render thread never writes the switch bytes the game thread owns and saves.
constexpr uint32_t kSwitchShadow = 30;

// The LOD distance a caster the camera does not see is drawn at: its farthest level.
constexpr float kHiddenCasterLodDistance = 1000.0f;

// avatarDraw_s.flags: always drawn, wherever it stands.
constexpr uint32_t kDrawFlagAlwaysCast = 0x2;

// The captured state an override is (the renderer manager's, docs/re/frame.md 4.2); null on the game thread.
const rendermanager::rendermanagerGlobalState_s* StateOf(const lightShadowDualOverride_s* override) {
  return reinterpret_cast<const rendermanager::rendermanagerGlobalState_s*>(override);
}

// The camera the casters' levels of detail are picked from.
const ml::mlVec* CameraOf(const rendermanager::rendermanagerGlobalState_s* state) {
  return state != nullptr ? &state->cameraPosition : cam::camMainGetPosPtr();
}

// The view the casters' shadows are seen in: the job's captured one, never the live camera from the render thread.
const ml::mlFrustum_s* ViewFrustumOf(const rendermanager::rendermanagerGlobalState_s* state) {
  return state != nullptr ? &state->frustum : &cam::camMainGetWorkspace()->clipFrustum;
}

// Whether a caster is drawn into the inner or the outer buffer: the always cast ones into both, else the inner takes
// those that reach into it and the outer those that twice their size does not keep wholly inside the inner.
bool DrawsInto(const lightShadowData_s& shadow, uint32_t slot, uint32_t outer) {
  if ((shadow.avatar->_draw.flags & kDrawFlagAlwaysCast) != 0) {
    return true;
  }
  return outer != 0 ? lightShadowShadowBufferDualGetIsSphereCompletelyWithinInnerFrustum(&shadow.position, slot, shadow.radius * 2.0f) == 0 : lightShadowShadowBufferDualGetIsSpherePartiallyWithinInnerFrustum(&shadow.position, slot, shadow.radius) != 0;
}

// The caster's nodes switched on: those that cast into the view for a swept test, else those in the light's frustum.
void EnableNodes(const lightShadowData_s& shadow, model::modelInst_s* model, const ml::mlMtx44* basis, ml::mlFrustum_s* frustum, const rendermanager::rendermanagerGlobalState_s* state) {
  if ((shadow.flags & kShadowFlagSweptVisibilityTest) != 0) {
    const ml::mlVec* const sun = state != nullptr ? &state->sunDirection : &lightMainGetWorkspace()->dirLightDir;
    gl::glModelEnableShadowCasterNodesCulled(model, frustum, &shadow.basis, ViewFrustumOf(state), CameraOf(state), sun);
  } else {
    gl::glModelProcessVisibility(model, frustum, basis, 0, CameraOf(state));
  }
}

// A caster that draws through its avatar's class: its model at its farthest level unless the camera sees it, its nodes
// culled, then the class's draw.
void DrawAvatar(const lightShadowData_s& shadow, scene::sceneObjDrawParams_s& params, ml::mlFrustum_s* frustum, const rendermanager::rendermanagerGlobalState_s* state) {
  avatar::avatarInst_s* const avatar = shadow.avatar;
  model::modelInst_s* const model = avatar->_model.draw;
  if (model != nullptr) {
    scenegraph::scenegraphInst_s& inst = model->sgInst;
    const bool farthest = (shadow.flags & kShadowFlagParentModelVisible) == 0 && inst.isExploding == 0;
    const int32_t useLod = inst.useLodDistanceOverride;
    const float lod = inst.lodDistanceOverride;
    if (farthest) {
      inst.useLodDistanceOverride = 1;
      inst.lodDistanceOverride = kHiddenCasterLodDistance;
    }
    gl::glModelSwitchOverlayBegin(model);
    gl::glModelSetSwitchState(model, kSwitchShadow, 1);
    const auto* const captured = static_cast<const avatar::avatarThreadState_s*>(shadow.threadState.get());
    EnableNodes(shadow, model, captured != nullptr ? &captured->basis : &avatar->_mtx.basis, frustum, state);
    if (farthest) {
      inst.useLodDistanceOverride = useLod;
      inst.lodDistanceOverride = lod;
    }
  }
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeShadowDepth);
  scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 1;
  reinterpret_cast<const avatar::avatarFunc_s*>(avatar->objectInstance.func.get())->draw(avatar, &params);
  if (model != nullptr) {
    gl::glModelSetSwitchState(model, kSwitchShadow, 0);
    gl::glModelSwitchOverlayEnd();
  }
  scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 0;
}

// A caster drawn as its model alone (the garden's background), at the basis it was added with.
void DrawModel(const lightShadowData_s& shadow, ml::mlFrustum_s* frustum, const rendermanager::rendermanagerGlobalState_s* state) {
  model::modelInst_s* const model = shadow.shadowModel;
  if (model == nullptr) {
    return;
  }
  gl::glModelSwitchOverlayBegin(model);
  gl::glModelSetSwitchState(model, kSwitchShadow, 1);
  EnableNodes(shadow, model, &shadow.basis, frustum, state);
  scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 1;
  gl::glModelDrawWithInvBasisMtx(model, &shadow.basis, nullptr, scene::kDrawPassOpaque, reinterpret_cast<const scene::sceneObjDrawView_s*>(state));
  scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 0;
  gl::glModelSetSwitchState(model, kSwitchShadow, 0);
  gl::glModelSwitchOverlayEnd();
}

// The plane that last culled a caster (0x83E9CD11), and the caster list being filled. Game thread only.
uint8_t g_casterCullPlane = 0;
uint32_t g_casterListIndex = 0;

}  // namespace

// The caster list being filled (g_shadowCasterListIndex, 0x82C495D0), read and written inline on the console.
uint32_t lightShadowGetShadowCasterListIndex() {
  return g_casterListIndex;
}

void lightShadowSetShadowCasterListIndex(uint32_t index) {
  g_casterListIndex = index;
}

uint8_t* lightShadowGetCasterCullPlane() {
  return &g_casterCullPlane;
}

uint32_t* lightShadowGetOverrideSpare() {
  static uint32_t spare = 0;
  return &spare;
}

// The override the dual render is handed is the job's captured state: its light and its four matrices.
const ml::mlVec* lightShadowDualOverrideGetLight(const lightShadowDualOverride_s* override) {
  return &StateOf(override)->sunPosition;
}

const ml::mlMtx44* lightShadowDualOverrideGetMatrix(const lightShadowDualOverride_s* override, uint32_t offset) {
  return &StateOf(override)->matrices[offset / sizeof(ml::mlMtx44)];
}

// lightShadowInit(): the caster lists emptied, the single and the dual buffers' matrices set to the identity and the
// focus point to the origin. (The console made the textures here too, and the point lights' cube buffer.)
void lightShadowInit() {
  lightShadowShadowBuffers_s* const buffers = lightShadowGetShadowBuffers();
  for (lightShadowShadowBuffer_s& buffer : buffers->buffers) {
    for (uint32_t i = 0; i < sizeof(buffer.unknown_6800); ++i) {
      buffer.unknown_6800[i] = static_cast<uint8_t>(i);
    }
    buffer.shadowCount = 0;
    buffer.lowPriorityShadowCount = 0;
    ml::mlMtxIdentity(&buffer.view);
    ml::mlMtxIdentity(&buffer.projection);
  }
  buffers->blockLocked = 0;
  lightShadowShadowBufferDual_s* const dual = lightShadowGetShadowBufferDual();
  for (lightShadowShadowBufferDualSlot_s& slot : dual->slots) {
    ml::mlMtxIdentity(&slot.innerView);
    ml::mlMtxIdentity(&slot.outerView);
    ml::mlMtxIdentity(&slot.innerProjection);
    ml::mlMtxIdentity(&slot.outerProjection);
  }
  dual->ignoreCamera = 0;
  dual->focusPoint = {0.0f, 0.0f, 0.0f};
}
DETIP_NATIVE(sub_8222BD50, lightShadowInit);

// lightShadowShadowBufferDualRender(context, view, projection, outer, override): the inner or the outer buffer drawn
// from the light: every caster of the frame's list that reaches it, depth only (draw mode 9, the cull mode turned
// round), under the list's lock. The matrices pushed and popped, the draw and cull modes put back to 0.
void lightShadowShadowBufferDualRender(void* context, const ml::mlMtx44* view, const ml::mlMtx44* projection, uint32_t outer, const lightShadowDualOverride_s* override) {
  const rendermanager::rendermanagerGlobalState_s* const state = StateOf(override);
  const uint32_t list = state != nullptr ? state->listParity : 0;
  auto* const device = static_cast<gpu::D3DDevice*>(context);
  thread::threadSpinLockNested_s* const lock = lightShadowGetShadowListLock(list);
  thread::threadSpinLockNestedLock(lock);

  render::View pass;
  pass.view = *view;
  pass.projection = *projection;
  pass.viewport = {0.0f, 0.0f, kShadowBufferSize, kShadowBufferSize};
  pass.depth_range[0] = 0.0f;
  pass.depth_range[1] = 1.0f;
  render::renderCommandBufferNextPass(device, outer != 0 ? render::PassId::kSunShadow1 : render::PassId::kSunShadow0, pass);

  gl::glModelSetTargetDevice(device);
  scenegraph::scenegraphDrawPushViewMtx();
  scenegraph::scenegraphDrawPushProjMtx();
  scenegraph::scenegraphDrawSetViewMtx(view);
  scenegraph::scenegraphDrawSetProjectionMtx(projection);
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeShadowDepth);
  scenegraph::scenegraphDrawSetCullMode(kCullModeShadow);
  ml::mlMtx44 viewProjection;
  d3dx::D3DXMatrixMultiply(&viewProjection, view, projection);
  ml::mlFrustum_s frustum;
  support::supportFrustumConstructFrustum(&viewProjection, &frustum);
  for (ml::mlVec4& plane : frustum.planes) {
    plane.w = -plane.w;  // supportFrustumNegateD
  }

  scene::sceneObjDrawParams_s params{};
  params.pass = scene::kDrawPassOpaque;
  params.mode = kDrawParamsShadow;
  params.device = device;
  params.state = reinterpret_cast<const scene::sceneObjDrawView_s*>(state);
  gl::glModelDrawBegin(scene::kDrawPassOpaque);
  const lightShadowShadowBuffer_s& casters = lightShadowGetShadowBuffers()->buffers[list];
  for (int32_t i = 0; i < casters.shadowCount; ++i) {
    const lightShadowData_s& shadow = casters.shadows[i];
    if ((shadow.flags & kShadowFlagValid) == 0 || !DrawsInto(shadow, list, outer)) {
      continue;
    }
    params.light = static_cast<const scene::sceneObjDrawLight_s*>(shadow.threadState.get());
    scenegraph::scenegraphDrawSetDrawMode(kDrawModeShadowDepth);
    if ((shadow.flags & kShadowFlagAvatarDrawFunc) != 0) {
      DrawAvatar(shadow, params, &frustum, state);
    } else {
      DrawModel(shadow, &frustum, state);
    }
  }
  gl::glModelDrawEnd();
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeDefault);
  scenegraph::scenegraphDrawSetCullMode(kCullModeDefault);
  scenegraph::scenegraphDrawPopViewMtx();
  scenegraph::scenegraphDrawPopProjMtx();
  thread::threadSpinLockNestedUnlock(lock);
}
DETIP_NATIVE(sub_8222B550, lightShadowShadowBufferDualRender);

// lightShadowShadowBufferRender(context, list, override): the single shadow buffer (a room's spot light, job 2) drawn
// from the light's matrices of the captured state, or of the list's buffer without one: every valid caster of the
// list, depth only (draw mode 9, the cull mode turned round), the matrices pushed and popped and the draw and cull modes
// put back to 0. A caster drawn through its avatar has its nodes culled against the light first; a model alone is drawn
// at the basis it was added with. Both are left with every node on. The console drew into the shadow depth surface and
// resolved it into the first buffer; natively the pass is that buffer's (renderCommandBufferNextPass), cleared by the
// frame script.
void lightShadowShadowBufferRender(void* context, uint32_t list, const lightShadowDualOverride_s* override) {
  const rendermanager::rendermanagerGlobalState_s* const state = StateOf(override);
  auto* const device = static_cast<gpu::D3DDevice*>(context);
  const lightShadowShadowBuffer_s& casters = lightShadowGetShadowBuffers()->buffers[list];
  const ml::mlMtx44* const view = state != nullptr ? &state->matrices[rendermanager::kGlobalStateShadowView] : &casters.view;
  const ml::mlMtx44* const projection = state != nullptr ? &state->matrices[rendermanager::kGlobalStateShadowProjection] : &casters.projection;

  render::View pass;
  pass.view = *view;
  pass.projection = *projection;
  pass.viewport = {0.0f, 0.0f, kShadowBufferSize, kShadowBufferSize};
  pass.depth_range[0] = 0.0f;
  pass.depth_range[1] = 1.0f;
  render::renderCommandBufferNextPass(device, render::PassId::kSunShadow0, pass);

  gl::glModelSetTargetDevice(device);
  scenegraph::scenegraphDrawPushViewMtx();
  scenegraph::scenegraphDrawPushProjMtx();
  scenegraph::scenegraphDrawSetViewMtx(view);
  scenegraph::scenegraphDrawSetProjectionMtx(projection);
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeShadowDepth);
  scenegraph::scenegraphDrawSetCullMode(kCullModeShadow);
  ml::mlMtx44 viewProjection;
  d3dx::D3DXMatrixMultiply(&viewProjection, view, projection);
  ml::mlFrustum_s frustum;
  support::supportFrustumConstructFrustum(&viewProjection, &frustum);

  scene::sceneObjDrawParams_s params{};
  params.pass = scene::kDrawPassOpaque;
  params.mode = kDrawParamsShadow;
  params.device = device;
  params.state = reinterpret_cast<const scene::sceneObjDrawView_s*>(state);
  gl::glModelDrawBegin(scene::kDrawPassOpaque);
  const ml::mlVec* const camera = CameraOf(state);
  for (int32_t i = 0; i < casters.shadowCount; ++i) {
    const lightShadowData_s& shadow = casters.shadows[i];
    scenegraph::scenegraphDrawSetDrawMode(kDrawModeShadowDepth);
    if ((shadow.flags & kShadowFlagValid) == 0) {
      continue;
    }
    if ((shadow.flags & kShadowFlagAvatarDrawFunc) != 0) {
      avatar::avatarInst_s* const avatar = shadow.avatar;
      params.light = static_cast<const scene::sceneObjDrawLight_s*>(shadow.threadState.get());
      model::modelInst_s* const model = avatar->_model.draw;
      if (model != nullptr) {
        gl::glModelSwitchOverlayBegin(model);
        gl::glModelSetSwitchState(model, kSwitchShadow, 1);
        gl::glModelProcessVisibility(model, &frustum, &avatar->_mtx.basis, 0, camera);
      }
      scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 1;
      reinterpret_cast<const avatar::avatarFunc_s*>(avatar->objectInstance.func.get())->draw(avatar, &params);
      scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 0;
      if (model == nullptr) {
        continue;
      }
      gl::glModelSetSwitchState(model, kSwitchShadow, 0);
      gl::glModelSwitchOverlayEnd();
      gl::glModelSetAllVisible(model, &avatar->_mtx.basis, 0, camera);
    } else {
      model::modelInst_s* const model = shadow.shadowModel;
      gl::glModelSwitchOverlayBegin(model);
      gl::glModelSetSwitchState(model, kSwitchShadow, 1);
      gl::glModelProcessVisibility(model, &frustum, &shadow.basis, 0, camera);
      scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 1;
      gl::glModelDrawWithInvBasisMtx(model, &shadow.basis, nullptr, scene::kDrawPassOpaque, reinterpret_cast<const scene::sceneObjDrawView_s*>(state));
      scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 0;
      gl::glModelSetSwitchState(model, kSwitchShadow, 0);
      gl::glModelSwitchOverlayEnd();
      gl::glModelSetAllVisible(model, &shadow.basis, 0, camera);
    }
  }
  gl::glModelDrawEnd();
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeDefault);
  scenegraph::scenegraphDrawSetCullMode(kCullModeDefault);
  scenegraph::scenegraphDrawPopViewMtx();
  scenegraph::scenegraphDrawPopProjMtx();
}
DETIP_NATIVE(sub_8222C7D8, lightShadowShadowBufferRender);

}  // namespace detip::native::light
