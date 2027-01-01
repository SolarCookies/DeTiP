// support_gen_cubemap, native: the water's environment cube (supportGenCubeMapGenerate, sub_8228C4A8, and
// meCreateCubeMap, sub_8228C860). The console drew the scene's first background model, seen from the world's origin,
// into the six faces of a 128 by 128 A8R8G8B8 cube once, when the garden's diggable surface first updated
// (diggableSurfaceUpdate); the water's pixel shader reflects it (diggableSurfaceDraw's W1 and W2, sampler 4), and takes
// the reflection pass where the cube is empty (its alpha 0). Natively the cube is a render texture
// (render/textures/render_textures.h) and each face an offscreen pass of the open frame (render_command_buffer.h,
// renderDeviceBeginOffscreen), drawn ahead of the frame's script.

#include <memory>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/gl/gl_model.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scenegraph/scenegraph.h"
#include "game/support/support_core.h"
#include "ml/ml_d3dx.h"
#include "render/render_frame.h"
#include "render/textures/render_textures.h"

namespace detip::native::support {

namespace {

using ml::mlMtx44;
using ml::mlVec;

constexpr uint32_t kCubeSize = 128;
constexpr float kFieldOfView = 1.5707964f;  // 90 degrees, a face's whole view
constexpr float kNearPlane = 1.0f;
constexpr float kFarPlane = 5000.0f;
constexpr int32_t kCullModeCube = 1;     // scenegraphDrawStaticWorkspace_s.cullMode while the faces draw
constexpr int32_t kCullModeDefault = 0;  // put back after
constexpr uint32_t kDrawPassOpaque = 1;

constexpr mlVec kOrigin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, the eye of every face
constexpr mlMtx44 kIdentity = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};  // g_animBindPoseMtx

// A face: where it looks from the origin and its up, in Direct3D's face order (+X, -X, +Y, -Y, +Z, -Z), as the table
// sub_8228C4A8 builds on its stack.
struct CubeFace {
  mlVec direction;
  mlVec up;
};

constexpr CubeFace kFaces[render::RenderTextures::kCubeFaces] = {
    {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
    {{-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}},
    {{0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
    {{0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}},
    {{0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}},
};

render::TextureId gCube;  // g_envCubeTex (0x83DBD3B4)

// meCreateCubeMap(): the cube, made once. The console also made a 128 by 128 colour surface and a D24S8 depth surface
// to draw the faces in before resolving each into the cube; natively the offscreen passes draw into the cube's face
// itself and the render texture's depth.
void meCreateCubeMap() {
  gCube = render::renderDeviceCreateRenderTexture({kCubeSize, kCubeSize, true});
}
DETIP_NATIVE(sub_8228C860, meCreateCubeMap);

// The pass's camera for a face: the face's view and the cube's projection over the whole face, with the reversed depth
// the models' pipelines draw with (the console cleared a normal depth to 1; the result is the same).
render::View FaceView(const mlMtx44& view, const mlMtx44& projection) {
  render::View pass;
  pass.view = view;
  pass.projection = projection;
  pass.position = kOrigin;
  pass.viewport = {0.0f, 0.0f, static_cast<float>(kCubeSize), static_cast<float>(kCubeSize)};
  pass.depth_range[0] = 1.0f;
  pass.depth_range[1] = 0.0f;
  return pass;
}

}  // namespace

render::TextureId supportGenCubeMapGetTexture() {
  return gCube;
}

// supportGenCubeMapGenerate(scene, pos): each face of the cube cleared to transparent black and the scene's first
// background model drawn into it from the origin, with the thread's view and projection matrices pushed and set to the
// face's and the cull mode turned (1) while they draw. The console drew with no view, which reads the lights and the
// camera as they are now; natively that is a state captured now, with the screen mask flag clear as no view gives it.
// pos is not read, as on the console.
void supportGenCubeMapGenerate(app::appScene_s* scene, [[maybe_unused]] const mlVec* pos) {
  if (!gCube) {
    meCreateCubeMap();
  }
  // The device the model draws go to (the game thread's, the main device).
  gpu::D3DDevice* const device = gl::glModelGetTargetDevice();
  if (!gCube || device == nullptr) {
    return;
  }
  avatar::avatarInst_s* const background = scene != nullptr ? supportBackgroundGetFirstBackgroundInst(scene) : nullptr;
  std::unique_ptr<rendermanager::rendermanagerGlobalState_s> state;
  if (background != nullptr) {
    state = std::make_unique<rendermanager::rendermanagerGlobalState_s>();
    rendermanager::rendermanagerCaptureGlobalState(state.get(), 0, 0, scene, 0);
    state->screenMaskValid = 0;
  }
  scenegraph::scenegraphDrawPushViewMtx();
  scenegraph::scenegraphDrawPushProjMtx();
  for (uint32_t face = 0; face < render::RenderTextures::kCubeFaces; ++face) {
    mlMtx44 view;
    mlMtx44 projection;
    d3dx::D3DXMatrixLookAtLH(&view, &kOrigin, &kFaces[face].direction, &kFaces[face].up);
    d3dx::D3DXMatrixPerspectiveFovLH(&projection, kFieldOfView, 1.0f, kNearPlane, kFarPlane);
    scenegraph::scenegraphDrawSetViewMtx(&view);
    scenegraph::scenegraphDrawSetProjectionMtx(&projection);
    scenegraph::scenegraphDrawSetCullMode(kCullModeCube);
    render::renderDeviceBeginOffscreen(device, FaceView(view, projection));
    if (background != nullptr) {
      model::modelInst_s* const model = background->_model.draw;
      gl::glModelSetAllVisible(model, &kIdentity, 0, cam::camMainGetPosPtr());
      gl::glModelDrawWithInvBasisMtx(model, &kIdentity, nullptr, kDrawPassOpaque, reinterpret_cast<const scene::sceneObjDrawView_s*>(state.get()));
    }
    render::renderDeviceEndOffscreen(device, render::Offscreen{gCube, face, true, {0.0f, 0.0f, 0.0f, 0.0f}});
  }
  scenegraph::scenegraphDrawPopViewMtx();
  scenegraph::scenegraphDrawPopProjMtx();
  scenegraph::scenegraphDrawSetCullMode(kCullModeDefault);
}
DETIP_NATIVE(sub_8228C4A8, supportGenCubeMapGenerate);

}  // namespace detip::native::support
