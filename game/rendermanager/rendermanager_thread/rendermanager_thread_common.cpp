// rendermanager_thread_common, native: the passes the render thread's jobs run. The main pass's opaque half (job 3,
// 0x82258368), its transparent half (job 4, 0x822589F8) and the screen mask job (job 6, 0x825351E8), converted from the
// IDB, the sun's dual shadow buffers (job 0, 0x822581D8), a point light's cube shadow (job 1, 0x82257E80), the single
// shadow buffer (job 2, 0x82258020) and the depth of field with the fog (job 5, 0x82258F30).

#include <utility>

#include "core/native.h"
#include "core/profile.h"
#include "game/avatar/avatar_types.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_types.h"
#include "game/gl/gl_model.h"
#include "game/draw/draw_postprocess/draw_postprocess_render.h"
#include "game/light/light.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_pending.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph.h"
#include "game/thread/thread.h"

namespace detip::native::rendermanager {

namespace {

constexpr uint32_t kGameThread = 0;
constexpr uint32_t kJobDualShadow = 0;
constexpr uint32_t kJobCubeShadow = 1;
constexpr uint32_t kJobRegularShadow = 2;
constexpr uint32_t kJobMainOpaque = 3;
constexpr uint32_t kJobMainTransparent = 4;
constexpr uint32_t kJobDofFog = 5;

// avatarDraw_s.flags: the avatar's model is culled node by node against the camera, rather than drawn whole.
constexpr uint32_t kDrawFlagCullNodes = 0x1;

// The pass's camera as the job's state holds it: the matrices, the output viewport, and the reversed depth range jobs 3
// and 4 set.
render::View ViewOf(const rendermanagerGlobalState_s& state) {
  render::View view;
  view.view = state.matrices[kGlobalStateView];
  view.projection = state.matrices[kGlobalStateProjection];
  view.position = state.cameraPosition;
  view.viewport = {static_cast<float>(state.viewport[0]), static_cast<float>(state.viewport[1]), static_cast<float>(state.viewport[2]), static_cast<float>(state.viewport[3])};
  return view;
}

// The game thread told that a job is done, so its record is no longer busy.
void SendJobFinished(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t type, uint32_t slot) {
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgJobFinished, kGameThread, &msg);
  auto* const done = static_cast<rendermanagerJobFinishedMsg_s*>(thread::threadMsgGetPayload(msg));
  *done = {.parity = parity, .type = type, .slot = slot, .resultA = 0, .resultB = 0, .manager = manager};
  thread::threadMsgSend(msg);
}

}  // namespace

// renderJob6ScreenMask(maskManager, manager, parity, parityCopy, scene, state, slot): the screen mask recorded into the
// job's command buffer (the mask manager's of the parity): with a garden, the occlusion queries the last fence let
// through read back first, then the garden's ground drawn into the mask. Its state's screen mask flag is cleared. The
// game thread is told the job is done, with whether it wants a fence after the buffer (the queries of the parity 0 job
// after a read). The original marks the buffer rendered after its mail; native code before, as the opaque job does.
void renderJob6ScreenMask(rendermanagerScreenMaskManager_s* maskManager, scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, [[maybe_unused]] uint32_t parityCopy, app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job screen mask");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobScreenMask);
  render::renderCommandBufferBegin(device, maskManager->commandBuffers[parity], render::PassId::kScreenMask, ViewOf(*state));
  state->screenMaskValid = 0;
  uint32_t fence = 0;
  if (scene != nullptr && scene->game->garden != nullptr) {
    renderJobRing_s* const ring = renderJobRingGet(thread::threadCurrentId());
    if (ring->flushed != 0) {
      ring->flushed = 0;
      screenMaskReadOcclusionQueries(maskManager, slot);
      ring->idle = 1;
    }
    if (ring->idle != 0 && parity == 0) {
      fence = 1;
      ring->idle = 0;
    }
    diggablesurface::diggableSurfaceDrawScreenMask(diggablesurface::diggableSurfaceOfScene(scene), scene, device, state);
  }
  render::renderCommandBufferEnd(device);
  maskManager->rendered[parity] = 1;
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgJobFinished, kGameThread, &msg);
  auto* const done = static_cast<rendermanagerJobFinishedMsg_s*>(thread::threadMsgGetPayload(msg));
  *done = {.parity = parity, .type = kJobScreenMask, .slot = slot, .resultA = 0, .resultB = 0, .fence = fence, .manager = manager, .maskManager = maskManager};
  thread::threadMsgSend(msg);
}
DETIP_NATIVE(sub_825351E8, renderJob6ScreenMask);

// rendermanagerThreadCommonRenderDualShadowBufferingPass(manager, parity, listParity, state, slot): the sun's two
// shadow buffers (job 0, 0x822581D8) recorded into the job's command buffer, a pass each, from the matrices of the
// captured state and the casters of its parity. Marked rendered before the mail, as the opaque job is.
void rendermanagerThreadCommonRenderDualShadowBufferingPass(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, [[maybe_unused]] uint32_t listParity, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job dual shadow");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobDualShadow);
  render::renderCommandBufferBegin(device, rendermanagerGetCommandBuffer(manager, parity, slot, kJobDualShadow), render::PassId::kCount, {});
  light::lightShadowShadowBufferDualRenderBothShadowBuffers(device, parity, reinterpret_cast<const light::lightShadowDualOverride_s*>(state));
  render::renderCommandBufferEnd(device);
  rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, kJobDualShadow);
  SendJobFinished(manager, parity, kJobDualShadow, slot);
}
DETIP_NATIVE(sub_822581D8, rendermanagerThreadCommonRenderDualShadowBufferingPass);

// rendermanagerThreadCommonRenderCubeShadowBufferingPass(manager, parity, listParity, state, slot): a point light's
// cube shadow (job 1, a room's second light: lightShadowCubeShadowBufferRender) recorded into the job's command buffer
// from the six faces of the list parity's buffer and its casters. Marked rendered before the mail, as the opaque job is.
void rendermanagerThreadCommonRenderCubeShadowBufferingPass(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t listParity, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job cube shadow");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobCubeShadow);
  render::renderCommandBufferBegin(device, rendermanagerGetCommandBuffer(manager, parity, slot, kJobCubeShadow), render::PassId::kCount, {});
  light::lightShadowCubeShadowBufferRender(device, listParity, reinterpret_cast<const light::lightShadowDualOverride_s*>(state));
  render::renderCommandBufferEnd(device);
  rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, kJobCubeShadow);
  SendJobFinished(manager, parity, kJobCubeShadow, slot);
}
DETIP_NATIVE(sub_82257E80, rendermanagerThreadCommonRenderCubeShadowBufferingPass);

// rendermanagerThreadCommonRenderRegularShadowBufferingPass(manager, parity, listParity, state, slot): the single shadow
// buffer (job 2, a room's spot light: lightShadowShadowBufferRender) recorded into the job's command buffer from the
// matrices of the captured state and the casters of the list parity. Marked rendered before the mail, as the opaque
// job is.
void rendermanagerThreadCommonRenderRegularShadowBufferingPass(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t listParity, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job regular shadow");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobRegularShadow);
  render::renderCommandBufferBegin(device, rendermanagerGetCommandBuffer(manager, parity, slot, kJobRegularShadow), render::PassId::kCount, {});
  light::lightShadowShadowBufferRender(device, listParity, reinterpret_cast<const light::lightShadowDualOverride_s*>(state));
  render::renderCommandBufferEnd(device);
  rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, kJobRegularShadow);
  SendJobFinished(manager, parity, kJobRegularShadow, slot);
}
DETIP_NATIVE(sub_82258020, rendermanagerThreadCommonRenderRegularShadowBufferingPass);

// rendermanagerThreadCommonRenderMainPassTransparent(manager, parity, listParity, scene, state, slot): the main pass's
// transparent half (job 4, 0x822589F8) recorded into the job's command buffer: every object of the draw list with a
// model drawn with pass 2 through its class's draw, its nodes as the opaque job left them. The console set the blend
// for the whole job (SRCALPHA / INVSRCALPHA, the alpha ONE / ONE); natively each model's record carries it
// (models/model_work.h, blended). Not carried yet: the alpha's ZERO / INVSRCALPHA the console set around objects whose
// captured state's word at +120 is set.
void rendermanagerThreadCommonRenderMainPassTransparent(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t listParity, [[maybe_unused]] app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job main transparent");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobMainTransparent);
  render::renderCommandBufferBegin(device, rendermanagerGetCommandBuffer(manager, parity, slot, kJobMainTransparent), render::PassId::kTransparent, ViewOf(*state));
  gl::glModelSetTargetDevice(device);
  scenegraph::scenegraphDrawSetViewMtx(&state->matrices[kGlobalStateView]);
  scenegraph::scenegraphDrawSetProjectionMtx(&state->matrices[kGlobalStateProjection]);
  scenegraph::scenegraphDrawSetDrawMode(state->drawMode);

  scene::sceneObjDrawParams_s params{};
  params.pass = scene::kDrawPassTransparent;
  params.device = device;
  params.state = reinterpret_cast<const scene::sceneObjDrawView_s*>(state);
  gl::glModelDrawBegin(scene::kDrawPassTransparent);
  const rendermanagerRenderList_s* const list = rendermanagerGetRenderList(manager, slot, listParity);
  for (int32_t i = 0; i < list->count; ++i) {
    const rendermanagerRenderUnit_s& unit = list->units[i];
    avatar::avatarInst_s* const object = unit.object;
    if (unit.enabled == 0 || object->_model.draw == nullptr) {
      continue;
    }
    params.light = reinterpret_cast<const scene::sceneObjDrawLight_s*>(unit.data.get());
    const auto* const funcs = reinterpret_cast<const avatar::avatarFunc_s*>(object->objectInstance.func.get());
    funcs->draw(object, &params);
  }
  gl::glModelDrawEnd();
  render::renderCommandBufferEnd(device);
  rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, kJobMainTransparent);
  SendJobFinished(manager, parity, kJobMainTransparent, slot);
}
DETIP_NATIVE(sub_822589F8, rendermanagerThreadCommonRenderMainPassTransparent);

// renderJob5LightVolumesDofFog(manager, parity, listParity, scene, state, slot): the light pools, the depth of field and
// the fog (job 5, 0x82258F30) recorded into the job's command buffer. Marked rendered before the mail, as the opaque job
// is.
void renderJob5LightVolumesDofFog(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, [[maybe_unused]] uint32_t listParity, [[maybe_unused]] app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job light volumes dof fog");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobDofFog);
  render::renderCommandBufferBegin(device, rendermanagerGetCommandBuffer(manager, parity, slot, kJobDofFog), render::PassId::kDofFog, ViewOf(*state));
  post::postDofFogComposite(device, state);
  render::renderCommandBufferEnd(device);
  rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, kJobDofFog);
  SendJobFinished(manager, parity, kJobDofFog, slot);
}
DETIP_NATIVE(sub_82258F30, renderJob5LightVolumesDofFog);

// rendermanagerThreadCommonRenderMainPassOpaque(manager, parity, listParity, scene, state, slot): the main pass's opaque
// half recorded into the job's command buffer: every object of the draw list with a model, its nodes culled against the
// captured frustum (or all switched on), its fur's physics prepass run when its model's root has one (pass bit 0x10;
// on the console recorded for the first tile only, so once a frame), then drawn with pass 1 through its class's draw.
void rendermanagerThreadCommonRenderMainPassOpaque(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t listParity, [[maybe_unused]] app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot) {
  DETIP_ZONE("render job main opaque");
  gpu::D3DDevice* const device = rendermanagerGetJobDevice(thread::threadCurrentId(), kJobMainOpaque);
  render::renderCommandBufferBegin(device, rendermanagerGetCommandBuffer(manager, parity, slot, kJobMainOpaque), render::PassId::kOpaque, ViewOf(*state));
  gl::glModelSetTargetDevice(device);
  scenegraph::scenegraphDrawSetViewMtx(&state->matrices[kGlobalStateView]);
  scenegraph::scenegraphDrawSetProjectionMtx(&state->matrices[kGlobalStateProjection]);
  scenegraph::scenegraphDrawSetDrawMode(state->drawMode);

  scene::sceneObjDrawParams_s params{};
  params.pass = scene::kDrawPassOpaque;
  params.device = device;
  params.state = reinterpret_cast<const scene::sceneObjDrawView_s*>(state);
  gl::glModelDrawBegin(scene::kDrawPassOpaque);
  const rendermanagerRenderList_s* const list = rendermanagerGetRenderList(manager, slot, listParity);
  for (int32_t i = 0; i < list->count; ++i) {
    const rendermanagerRenderUnit_s& unit = list->units[i];
    avatar::avatarInst_s* const object = unit.object;
    if (unit.enabled == 0 || object->_model.draw == nullptr) {
      continue;
    }
    const auto* const captured = static_cast<const avatar::avatarThreadState_s*>(unit.data.get());
    params.light = reinterpret_cast<const scene::sceneObjDrawLight_s*>(captured);
    const ml::mlMtx44* const basis = captured != nullptr ? &captured->basis : &object->_mtx.basis;
    if ((object->_draw.flags & kDrawFlagCullNodes) != 0) {
      gl::glModelProcessVisibility(object->_model.draw, &state->frustum, basis, 0, &state->cameraPosition);
    } else {
      gl::glModelSetAllVisible(object->_model.draw, basis, 0, &state->cameraPosition);
    }
    const scenegraph::dbScenegraph_s* const sg = object->_model.model != nullptr ? object->_model.model->runtime->scenegraph.get() : nullptr;
    if (sg != nullptr && sg->sgRoot != nullptr && (sg->sgRoot->passMask & scenegraph::kPassMaskFur) != 0) {
      model::modelInst_s* const draw = object->_model.draw;
      scenegraph::scenegraphDrawFurPhysicsPrepass(sg, gl::glModelGetScenegraphInst(draw), gl::glModelGetPoseOfView(draw, params.state), captured != nullptr ? &captured->basis : nullptr, device, state);
    }
    const auto* const funcs = reinterpret_cast<const avatar::avatarFunc_s*>(object->objectInstance.func.get());
    funcs->draw(object, &params);
  }
  gl::glModelDrawEnd();
  render::renderCommandBufferEnd(device);
  // Marked before the mail, which frees the game thread to run the buffer (the original sent the mail first, so the
  // first frame could find the buffer not marked yet).
  rendermanagerSystemCommonSetCommandBufferHasBeenRendered(manager, parity, slot, kJobMainOpaque);
  SendJobFinished(manager, parity, kJobMainOpaque, slot);
}
DETIP_NATIVE(sub_82258368, rendermanagerThreadCommonRenderMainPassOpaque);

}  // namespace detip::native::rendermanager
