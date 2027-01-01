// entity_avatar_pinata_watercontainer, native: entityAvatarPinataWaterContainerDraw (0x8237B4E8, converted from the
// IDB). A container with water (a model with switch 1, its avatar's membranes of type 3) is drawn in the transparent
// pass several times over through its switch states, the stencil counting where the water is seen: the first draws
// write only the stencil, the later ones draw the container and its water where the stencil allows. The original set
// the device's stencil, colour write and depth words by hand between the draws; natively they go through the device
// record (game/render/render_device_draw.h), and the models drawn meanwhile take them (renderDeviceSetModelsTakeState).

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_watercontainer.h"

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/draw/draw_device_pending.h"
#include "game/gl/gl_model.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph.h"
#include "game/video/video.h"
#include "game/video/video_types.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

// A debug switch the original checks first (0x83E9CDF8); the retail game never sets it.
constexpr bool kWaterContainersOff = false;

constexpr uint32_t kSwitchWater = 1;      // the switch whose states the draws step through
constexpr uint32_t kSwitchSurface = 2;    // the shop keepers' second switch
constexpr uint32_t kMembraneWater = 0x8;  // the avatar's cached membrane type mask (+0x270), type 3
constexpr uint32_t kSwitchWaterLiquid = 1;  // the water switch's state that shows the liquid

// The device words the draws set (D3DCMPFUNC, D3DSTENCILOP, D3DCOLORWRITEENABLE).
constexpr uint32_t kCompareEqual = 2;
constexpr uint32_t kCompareLessEqual = 3;
constexpr uint32_t kCompareNotEqual = 5;
constexpr uint32_t kCompareGreaterEqual = 6;
constexpr uint32_t kCompareAlways = 7;
constexpr uint32_t kStencilKeep = 0;
constexpr uint32_t kStencilReplace = 2;
constexpr uint32_t kStencilIncrementClamp = 3;
constexpr uint32_t kColourNone = 0;
constexpr uint32_t kColourAll = 15;

// What every draw of one container shares.
struct Container {
  avatarInst_s* avatar;
  model::modelInst_s* model;
  const scene::sceneObjDrawParams_s* params;
  const ml::mlMtx44* basis;
  ml::mlVec eye;
};

// One draw with the water switch in `state`, its nodes made visible from the eye; the draw's answer.
int32_t Draw(const Container& c, uint32_t state) {
  gl::glModelSetSwitchState(c.model, kSwitchWater, state);
  gl::glModelSetAllVisible(c.model, c.basis, c.params->view, &c.eye);
  return avatar::meDrawInst(c.avatar, c.params);
}

// The same with the faces culled the other way round.
int32_t DrawInsideOut(const Container& c, uint32_t state) {
  gl::glModelSetSwitchState(c.model, kSwitchWater, state);
  gl::glModelSetAllVisible(c.model, c.basis, c.params->view, &c.eye);
  scenegraph::scenegraphDrawSetCullMode(1);
  scenegraph::scenegraphDrawInvalidateState();
  const int32_t drew = avatar::meDrawInst(c.avatar, c.params);
  scenegraph::scenegraphDrawSetCullMode(0);
  scenegraph::scenegraphDrawInvalidateState();
  return drew;
}

// Whether the avatar is a container with water: its model has the water switch and its membranes include the water's.
bool HasWater(const avatarInst_s* avatar) {
  model::modelInst_s* const model = avatar->_model.draw;
  return model != nullptr && avatar::avatarModelIsSwitchPresent(model, kSwitchWater) != 0 && (avatar->_model.membraneList.cachedMembraneTypeMask & kMembraneWater) != 0;
}

// The state both ways start from: no colour written, the stencil on (as the device has a depth buffer) passing always
// and keeping on a fail and a Z fail, Z on; the models drawn meanwhile take it. The original left the depth writes and
// the compare as the pass's earlier draws had set them; native models set nothing on the device, so they are set here.
void BeginStencil(gpu::D3DDevice* device, uint32_t normal) {
  const uint32_t depthBuffer = render::renderDeviceHasDepthBuffer(device) != 0 ? 1u : 0u;
  render::renderDeviceSetModelsTakeState(device, 1);
  render::renderDeviceSetColourWriteMask(device, kColourNone);
  render::renderDeviceSetStencilEnable(device, depthBuffer);
  render::renderDeviceSetStencilZFail(device, kStencilKeep);
  render::renderDeviceSetStencilFail(device, kStencilKeep);
  render::renderDeviceSetDepthEnable(device, 1);
  render::renderDeviceSetDepthTest(device, depthBuffer);
  render::renderDeviceSetDepthWrite(device, 1);
  render::renderDeviceSetDepthFunc(device, normal);
  render::renderDeviceSetStencilFunc(device, kCompareAlways);
}

void EndStencil(gpu::D3DDevice* device) {
  render::renderDeviceSetStencilEnable(device, 0);
  render::renderDeviceSetModelsTakeState(device, 0);
}

// The shop keepers' way, with switch 2 at 1: switch state 0 marks the stencil (1), state 2 counts up where it equals 1
// behind what is drawn, then with colour on the inside out draw where the stencil is not 0 (Z always), state 3 over
// all, state 1 where it is 2 and state 0 where it is 1.
int32_t DrawShopKeeper(const Container& c, gpu::D3DDevice* device, uint32_t normal, uint32_t inverted) {
  gl::glModelSetSwitchState(c.model, kSwitchSurface, 1);
  BeginStencil(device, normal);
  render::renderDeviceSetStencilPass(device, kStencilReplace);
  render::renderDeviceSetStencilRef(device, 1);
  int32_t result = Draw(c, 0);

  render::renderDeviceSetStencilPass(device, kStencilIncrementClamp);
  render::renderDeviceSetStencilRef(device, 1);
  render::renderDeviceSetStencilFunc(device, kCompareEqual);
  render::renderDeviceSetDepthFunc(device, inverted);
  result |= Draw(c, 2);

  render::renderDeviceSetColourWriteMask(device, kColourAll);
  render::renderDeviceSetDepthFunc(device, kCompareAlways);
  render::renderDeviceSetStencilRef(device, 0);
  render::renderDeviceSetStencilFunc(device, kCompareNotEqual);
  render::renderDeviceSetStencilPass(device, kStencilKeep);
  result = DrawInsideOut(c, 0);

  render::renderDeviceSetDepthFunc(device, normal);
  gl::glModelSetSwitchState(c.model, kSwitchSurface, 0);
  render::renderDeviceSetStencilFunc(device, kCompareAlways);
  result |= Draw(c, 3);

  gl::glModelSetSwitchState(c.model, kSwitchSurface, 1);
  render::renderDeviceSetStencilFunc(device, kCompareEqual);
  render::renderDeviceSetStencilRef(device, 2);
  result |= Draw(c, 1);

  render::renderDeviceSetStencilRef(device, 1);
  result |= Draw(c, 0);
  gl::glModelSetSwitchState(c.model, kSwitchSurface, 0);
  EndStencil(device);
  return result;
}

// The watering can's way: the stencil counts up over the inside out draw (state 0), then over state 2 where it is 1,
// and again without Z where it is 2; state 0 is drawn over all without Z writes and inside out where the stencil is
// not 0 (Z always), all without colour; then with colour state 2 where it is 4 (no Z writes), state 0 where it is 2
// and where it is 4, and state 1 where it is 3.
int32_t DrawWateringCan(const Container& c, gpu::D3DDevice* device, uint32_t normal) {
  BeginStencil(device, normal);
  render::renderDeviceSetStencilPass(device, kStencilIncrementClamp);
  int32_t result = DrawInsideOut(c, 0);

  render::renderDeviceSetStencilRef(device, 1);
  render::renderDeviceSetStencilFunc(device, kCompareEqual);
  result |= Draw(c, 2);

  render::renderDeviceSetDepthEnable(device, 0);
  render::renderDeviceSetDepthTest(device, 0);
  render::renderDeviceSetStencilRef(device, 2);
  result |= Draw(c, 2);

  render::renderDeviceSetDepthEnable(device, 1);
  render::renderDeviceSetDepthTest(device, render::renderDeviceHasDepthBuffer(device) != 0 ? 1u : 0u);
  render::renderDeviceSetDepthWrite(device, 0);
  render::renderDeviceSetStencilFunc(device, kCompareAlways);
  result = Draw(c, 0);

  render::renderDeviceSetDepthWrite(device, 1);
  render::renderDeviceSetDepthFunc(device, kCompareAlways);
  render::renderDeviceSetStencilRef(device, 0);
  render::renderDeviceSetStencilFunc(device, kCompareNotEqual);
  render::renderDeviceSetStencilPass(device, kStencilKeep);
  result = DrawInsideOut(c, 0);

  render::renderDeviceSetDepthFunc(device, normal);
  render::renderDeviceSetColourWriteMask(device, kColourAll);
  render::renderDeviceSetStencilFunc(device, kCompareEqual);
  render::renderDeviceSetStencilRef(device, 4);
  render::renderDeviceSetDepthWrite(device, 0);
  result |= Draw(c, 2);

  render::renderDeviceSetDepthWrite(device, 1);
  render::renderDeviceSetStencilRef(device, 2);
  result |= Draw(c, 0);

  render::renderDeviceSetStencilRef(device, 4);
  result |= Draw(c, 0);

  render::renderDeviceSetStencilRef(device, 3);
  result |= Draw(c, 1);
  EndStencil(device);
  return result;
}

}  // namespace

int32_t entityAvatarPinataWaterContainerDraw(avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params, int32_t* result, uint32_t shopKeeper) {
  if ((params->pass & scene::kDrawPassTransparent) == 0 || kWaterContainersOff) {
    return 0;
  }
  if (!HasWater(avatar)) {
    return 0;
  }
  model::modelInst_s* const model = avatar->_model.draw;
  // The view captured for the job (else the game's own state) and the object's thread state (else the avatar).
  const auto* const view = reinterpret_cast<const rendermanager::rendermanagerGlobalState_s*>(params->state.get());
  const auto* const light = reinterpret_cast<const avatar::avatarThreadState_s*>(params->light.get());
  const uint32_t reversed = view != nullptr ? view->floatingPointDepth : static_cast<uint32_t>(video::videoMainGetWorkspace()->reversedDepth);
  Container c{avatar, model, params, light != nullptr ? &light->basis : &avatar->_mtx.basis, {}};
  if (view != nullptr) {
    c.eye = view->cameraPosition;
  } else {
    cam::camMainGetPos(&c.eye);
  }
  // The depth compare that keeps what is in front, and the one that keeps what is behind.
  const uint32_t normal = reversed != 0 ? kCompareGreaterEqual : kCompareLessEqual;
  const uint32_t inverted = reversed != 0 ? kCompareLessEqual : kCompareGreaterEqual;
  gpu::D3DDevice* const device = params->device;
  // The draws step the switches in the thread's switch overlay (native only; the original wrote the model, from the
  // render side, and left the last state there for saves to catch), so the game's own switch bytes stay the game's.
  gl::glModelSwitchOverlayBegin(model);
  *result = shopKeeper != 0 ? DrawShopKeeper(c, device, normal, inverted) : DrawWateringCan(c, device, normal);
  gl::glModelSwitchOverlayEnd();
  return 1;
}
DETIP_NATIVE(sub_8237B4E8, entityAvatarPinataWaterContainerDraw);

WaterContainerLiquid::WaterContainerLiquid(const avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params) {
  if (params->pass != scene::kDrawPassOpaque || params->mode != 0 || params->state == nullptr || params->light == nullptr || !HasWater(avatar)) {
    return;
  }
  model::modelInst_s* const model = avatar->_model.draw;
  const auto* const view = reinterpret_cast<const rendermanager::rendermanagerGlobalState_s*>(params->state.get());
  const auto* const light = reinterpret_cast<const avatar::avatarThreadState_s*>(params->light.get());
  gl::glModelSwitchOverlayBegin(model);
  gl::glModelSetSwitchState(model, kSwitchWater, kSwitchWaterLiquid);
  gl::glModelSetAllVisible(model, &light->basis, params->view, &view->cameraPosition);
  shown_ = true;
}

WaterContainerLiquid::~WaterContainerLiquid() {
  if (shown_) {
    gl::glModelSwitchOverlayEnd();
  }
}

}  // namespace detip::native::entity
