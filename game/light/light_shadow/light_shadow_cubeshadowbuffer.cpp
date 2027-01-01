// light_shadow_cubeshadowbuffer, native: the cube shadow buffers of the point lights: a view and a projection for each
// of the six faces around the light, the casters and their render (job 1, a room's second light).
//
// On the console the six faces were drawn one after another into a 512 x 512 depth surface and each resolved into its
// face of g_pointShadowCubeTex. Natively they are drawn side by side into the renderer's cube shadow map (one pass,
// render/frame/frame_targets.h), each face turning the pass to its own view and its part of the map.

#include <array>
#include <bit>

#include "game/light/light.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/ds/ds_types.h"
#include "game/gl/gl_model.h"
#include "game/light/light_pending.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph.h"
#include "game/support/support_core.h"
#include "ml/ml_vec_ops.h"
#include "render/frame/frame_targets.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::light {

namespace {

constexpr float kFieldOfView = std::bit_cast<float>(0x3FC90FDBu);  // 0x82161234, pi / 2: a cube face's quarter turn
constexpr float kFarPlane = 1000.0f;                               // 0x82161168

// One cube face (28 byte entries at 0x820EBDF0): its index, the direction it looks in and its up vector.
struct CubeFace {
  uint32_t index;
  ml::mlVec direction;
  ml::mlVec up;
};

constexpr CubeFace kCubeFaces[kCubeShadowFaces] = {
    {0, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
    {1, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
    {2, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}},
    {3, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
    {4, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}},
    {5, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}},
};

// sceneObjDrawParams_s.mode in the shadow passes, and the draw and cull modes the faces are drawn with and left at.
constexpr int32_t kDrawParamsShadow = 2;
constexpr int32_t kDrawModeShadowDepth = 9;
constexpr int32_t kDrawModeDefault = 0;
constexpr int32_t kCullModeShadow = 1;
constexpr int32_t kCullModeDefault = 0;

// Native only: each caster's thread state as it was added (the pose and basis its tick captured), beside the guest's
// lists so their layout stays the console's. The faces draw an avatar through it, as the single and dual shadow buffers
// do, so the render thread never reads what the game thread is changing.
std::array<std::array<const avatar::avatarThreadState_s*, kCubeShadowCasters>, kCubeShadowBufferCount> g_casterStates{};

// A face's part of the renderer's cube shadow map, in the game's pixels: three across and two down, in face order.
render::Viewport FaceViewport(uint32_t face) {
  const float side = static_cast<float>(render::frame::kGameCubeShadowFaceSize);
  const uint32_t across = render::frame::kCubeShadowFacesAcross;
  return {static_cast<float>(face % across) * side, static_cast<float>(face / across) * side, side, side};
}

// A caster that draws through its avatar's class: its nodes in the face's frustum switched on, the class's draw from the
// thread state it was added with, then every node on again.
void DrawAvatar(const lightShadowCubeShadowModel_s& caster, const avatar::avatarThreadState_s* captured, scene::sceneObjDrawParams_s& params, ml::mlFrustum_s* frustum, const ml::mlVec* camera) {
  avatar::avatarInst_s* const avatar = caster.avatar;
  model::modelInst_s* const model = avatar->_model.draw;
  const ml::mlMtx44* const basis = captured != nullptr ? &captured->basis : &avatar->_mtx.basis;
  if (model != nullptr) {
    gl::glModelProcessVisibility(model, frustum, basis, 0, camera);
  }
  params.light = reinterpret_cast<const scene::sceneObjDrawLight_s*>(captured);
  reinterpret_cast<const avatar::avatarFunc_s*>(avatar->objectInstance.func.get())->draw(avatar, &params);
  if (model != nullptr) {
    gl::glModelSetAllVisible(model, basis, 0, camera);
  }
}

// A caster drawn as its model alone, at the basis it was added with.
void DrawModel(const lightShadowCubeShadowModel_s& caster, ml::mlFrustum_s* frustum, const ml::mlVec* camera, const rendermanager::rendermanagerGlobalState_s* state) {
  model::modelInst_s* const model = caster.model;
  if (model == nullptr) {
    return;
  }
  gl::glModelProcessVisibility(model, frustum, &caster.matrix, 0, camera);
  gl::glModelDrawWithInvBasisMtx(model, &caster.matrix, nullptr, scene::kDrawPassOpaque, reinterpret_cast<const scene::sceneObjDrawView_s*>(state));
  gl::glModelSetAllVisible(model, &caster.matrix, 0, camera);
}

}  // namespace

// lightShadowGetCubeShadowBuffers(): the two cube shadow buffers, made cleared on first use.
lightShadowCubeShadowBuffer_s* lightShadowGetCubeShadowBuffers() {
  static lightShadowCubeShadowBuffer_s* const buffers = NewArray<lightShadowCubeShadowBuffer_s>(kCubeShadowBufferCount);
  return buffers;
}

// lightShadowCubeShadowBufferBuildTransformMatrices(pos, buffer): the buffer's light position kept, and for each of
// the six cube faces a view matrix looking from the light along the face's direction and a square quarter turn
// projection from 1 to 1000. The position also becomes the global light source override, made active.
void lightShadowCubeShadowBufferBuildTransformMatrices(const ml::mlVec* pos, uint32_t buffer) {
  lightShadowCubeShadowBuffer_s& cube = lightShadowGetCubeShadowBuffers()[buffer];
  cube.position = *pos;
  for (uint32_t face = 0; face < kCubeShadowFaces; ++face) {
    const CubeFace& entry = kCubeFaces[face];
    const ml::mlVec at = entry.direction + *pos;
    d3dx::D3DXMatrixLookAtLH(&cube.view[face], pos, &at, &entry.up);
    d3dx::D3DXMatrixPerspectiveFovLH(&cube.projection[face], kFieldOfView, 1.0f, 1.0f, kFarPlane);
  }
  lightShadowGlobalLightSourceOverride_s* override = lightShadowGetGlobalLightSourceOverrideData();
  override->active = 1;
  override->source = cube.position;
}
DETIP_NATIVE(sub_8222A8F0, lightShadowCubeShadowBufferBuildTransformMatrices);

// lightShadowCubeShadowBufferAddModelToShadowList(avatar, buffer, distance): the avatar's model added to the cube shadow
// buffer's casters (256 at most) with its basis, position and distance. (The guest takes two register leftovers before
// buffer, which it does not read.) Natively the avatar's thread state is kept beside it for the render.
void lightShadowCubeShadowBufferAddModelToShadowList(avatar::avatarInst_s* avatar, uint32_t buffer, float distance) {
  lightShadowCubeShadowBuffer_s& cube = lightShadowGetCubeShadowBuffers()[buffer];
  const int32_t count = cube.modelCount;
  if (count >= static_cast<int32_t>(kCubeShadowCasters)) {
    return;
  }
  g_casterStates[buffer][count] = avatar->_threadStateContainer.state.get();
  lightShadowCubeShadowModel_s& model = cube.models[count];
  model.inUse = 1;
  model.avatar = avatar;
  model::modelInst_s* const glModel = avatar->_model.draw.get();
  model.distance = distance;
  model.model = glModel;
  model.flag = 1;
  if (&avatar->_mtx.basis != &model.matrix) {
    model.matrix = avatar->_mtx.basis;
  }
  avatar::avatarPosGet(avatar, &model.position);
  ++cube.modelCount;
}
DETIP_NATIVE(sub_8222A858, lightShadowCubeShadowBufferAddModelToShadowList);

// lightShadowCubeShadowBufferRender(context, list, override): the list's cube shadow (job 1) drawn, face by face, from
// the six views and projections its buffer was built with: each caster in use whose sphere reaches into the face's
// frustum, depth only (draw mode 9, the cull mode turned round), its nodes culled against the frustum with the plane
// distances turned round (supportFrustumNegateD) and its levels of detail picked from the captured camera. The matrices
// are pushed and popped, the draw and cull modes put back to 0, and the list emptied for the next time it is filled.
// The console cleared and resolved each face; natively the map is cleared by the frame script and each face turns the
// pass to its part (renderCommandBufferSetView).
void lightShadowCubeShadowBufferRender(void* context, uint32_t list, const lightShadowDualOverride_s* override) {
  const auto* const state = reinterpret_cast<const rendermanager::rendermanagerGlobalState_s*>(override);
  auto* const device = static_cast<gpu::D3DDevice*>(context);
  lightShadowCubeShadowBuffer_s& cube = lightShadowGetCubeShadowBuffers()[list];
  const ml::mlVec* const camera = state != nullptr ? &state->cameraPosition : cam::camMainGetPosPtr();
  render::renderCommandBufferNextPass(device, render::PassId::kCubeShadow, {});

  gl::glModelSetTargetDevice(device);
  scenegraph::scenegraphDrawPushViewMtx();
  scenegraph::scenegraphDrawPushProjMtx();
  scene::sceneObjDrawParams_s params{};
  params.pass = scene::kDrawPassOpaque;
  params.mode = kDrawParamsShadow;
  params.device = device;
  params.state = reinterpret_cast<const scene::sceneObjDrawView_s*>(state);
  gl::glModelDrawBegin(scene::kDrawPassOpaque);
  for (uint32_t face = 0; face < kCubeShadowFaces; ++face) {
    render::View pass;
    pass.view = cube.view[face];
    pass.projection = cube.projection[face];
    pass.viewport = FaceViewport(face);
    pass.depth_range[0] = 0.0f;
    pass.depth_range[1] = 1.0f;
    render::renderCommandBufferSetView(device, pass);

    ml::mlMtx44 viewProjection;
    d3dx::D3DXMatrixMultiply(&viewProjection, &cube.view[face], &cube.projection[face]);
    ml::mlFrustum_s frustum;
    support::supportFrustumConstructFrustum(&viewProjection, &frustum);
    ml::mlFrustum_s nodes = frustum;
    for (ml::mlVec4& plane : nodes.planes) {
      plane.w = -plane.w;  // supportFrustumNegateD
    }
    scenegraph::scenegraphDrawSetViewMtx(&cube.view[face]);
    scenegraph::scenegraphDrawSetProjectionMtx(&cube.projection[face]);
    scenegraph::scenegraphDrawSetCullMode(kCullModeShadow);
    for (int32_t i = 0; i < cube.modelCount; ++i) {
      const lightShadowCubeShadowModel_s& caster = cube.models[i];
      if (caster.inUse == 0 || support::supportFrustumIsSpherePartiallyEnclosed(&frustum, &caster.position, caster.distance) == 0) {
        continue;
      }
      scenegraph::scenegraphDrawSetDrawMode(kDrawModeShadowDepth);
      scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 1;
      if (caster.flag != 0) {
        DrawAvatar(caster, g_casterStates[list][i], params, &nodes, camera);
      } else {
        DrawModel(caster, &nodes, camera, state);
      }
      scenegraph::scenegraphDrawGetWorkspace()->opaqueAlphaBlend = 0;
    }
  }
  gl::glModelDrawEnd();
  scenegraph::scenegraphDrawSetDrawMode(kDrawModeDefault);
  scenegraph::scenegraphDrawPopViewMtx();
  scenegraph::scenegraphDrawPopProjMtx();
  scenegraph::scenegraphDrawSetCullMode(kCullModeDefault);
  cube.modelCount = 0;
}
DETIP_NATIVE(sub_8222AA10, lightShadowCubeShadowBufferRender);

// lightShadowCubeShadowFindSecondLight(): with more than one point light, the place in the light order of the first
// light after the main one that has no spot (type 0), the light a spot lit room's cube shadow is drawn for; -1 when
// none has. The pre tiling draws then take the light's position by that place, as the console does.
int32_t lightShadowCubeShadowFindSecondLight() {
  const ds::dsList_s* const lights = lightMainGetWorkspace()->pointLightList;
  if (lights == nullptr || lights->listSize <= 1 || lightMainGetNumPointLights() <= 1) {
    return -1;
  }
  for (int32_t i = 1; i < lightMainGetNumPointLights(); ++i) {
    if (lightMainGetPointLightType(lightMainGetOrderedPointLightRef(i)) == 0) {
      return i;
    }
  }
  return -1;
}

}  // namespace detip::native::light
