// ui_xui_class_pinata_avatarviewer_ida, native: the avatar viewer's tick (the avatar made once its bundles are in,
// turned, animated, lit, ticked and drawn into the viewer's offscreen target) and its lighting step. Retail 0x825B87C8
// and 0x825B9910, never decompiled in stage 1
// game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_avatarviewer.cpp, so converted straight from the
// IDB.
//
// Natively the offscreen target is a render texture (game/render/render_command_buffer.h): the draws from the begin to
// the resolve are an offscreen pass seen through the ortho camera, and a model draw is recorded with a render state
// captured once the viewer's lights and camera are set, as the console's draws read them from the device then.

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_avatarviewer_ida.h"

#include <cstdint>
#include <memory>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/db/db_types.h"
#include "game/light/light_types.h"
#include "game/modding/materials/materials.h"
#include "game/modding/variants/variant_looks.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/render/render_command_buffer.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::app {

// DeTiP's frame step (DeltaTick, 0x83D30254). (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::light {

// The light workspace (0x82C3C010). (As in light.h, whose forward declarations clash beside this file's headers.)
lightMainWorkspace_s* lightMainGetWorkspace();

}  // namespace detip::native::light

namespace detip::native::ui {

namespace {

using avatar::avatarInst_s;

// The shown tag's classes that animate a plant's journal (5 and 6), and those drawn with no offset across (0 and 2).
constexpr int32_t kClassPlant = 5;
constexpr int32_t kClassTree = 6;
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassHelper = 2;

// The tag drawn without fur (2071), the fur's layer jump, and the model passes the viewer draws.
constexpr int32_t kTagNoFur = 2071;
constexpr int32_t kFurLayerJump = 16;
constexpr uint32_t kPassFur = 8;
constexpr uint32_t kPassOpaque = 1;
constexpr uint32_t kPassTransparent = 2;

// The viewer's lights: the defaults the lit viewer uses (0x82BF7ED8: the ambient, the directional colour and its
// direction), kept and written over by the tweak values when those are switched on.
struct ViewerLights_s {
  ml::mlVec4 ambient;
  ml::mlVec4 directional;
  ml::mlVec direction;
};
ViewerLights_s g_lights = {{0.5f, 0.5f, 0.5f, 1.0f}, {0.4f, 0.4f, 0.4f, 1.0f}, {0.0f, 0.3f, -0.5f}};

// The tweak values (0x83D1F818 to 0x83D1F84C): switched on, they replace the ambient, and the directional colour and
// direction. Nothing in the retail game sets them.
struct ViewerLightTweaks_s {
  uint32_t ambientOn;
  ml::mlVec4 ambient;
  uint32_t directionalOn;
  ml::mlVec4 directional;
  uint8_t unknown_24[4];
  ml::mlVec direction;
};
ViewerLightTweaks_s g_tweaks = {};

// The lights an unlit viewer uses (0x83E9CE4C and 0x83E9CE5C): the ambient and the directional colour, both clear.
ml::mlVec4 g_unlitAmbient = {};
ml::mlVec4 g_unlitDirectional = {};

// The scene's step this frame, none while it is paused (a NaN pause counting as paused).
float SceneStep(const app::appScene_s* scene) {
  if (!(scene->timer.pauseTimer <= 0.0f)) {
    return 0.0f;
  }
  return scene->timer.scale * app::appGetDeltaTick();
}

// An angle turned on by its step and taken back once by a whole turn when it passes one.
void TurnAngle(float* angle, float value) {
  *angle = value;
  if (value > ml::kTwoPi) {
    *angle = value - ml::kTwoPi;
  }
}

// A colour as the guest loads it as a word: red in the high byte.
uint32_t ColourWord(const ml::mlColour_s& colour) {
  return (static_cast<uint32_t>(colour.r) << 24) | (static_cast<uint32_t>(colour.g) << 16) | (static_cast<uint32_t>(colour.b) << 8) | colour.a;
}

// The offscreen pass seen through the main camera as meOrthoCameraEnable left it: its projection over the viewport and
// its identity view, the viewport's pixels from the target's top left corner (the rectangle the resolve copies).
render::View OrthoView() {
  const cam::camMainWorkspace_s* main = cam::camMainGetWorkspace();
  render::View view;
  view.view = main->viewMtx;
  view.projection = main->projMtx;
  view.viewport = {0.0f, 0.0f, static_cast<float>(main->viewport.w), static_cast<float>(main->viewport.h)};
  return view;
}

// The render state the viewer's model draws are recorded with: the lights the viewer set, the ortho camera and the
// active scene's pose buffer (the pose glModelGetPose gives, which the original's draws without a view read), with the
// point lights off (the original empties the light workspace's list) and no screen mask (no view gives it). Null
// without an active scene.
std::unique_ptr<rendermanager::rendermanagerGlobalState_s> CaptureViewerState() {
  app::appScene_s* scene = app::appSceneGetActiveScene();
  if (scene == nullptr) {
    return nullptr;
  }
  auto state = std::make_unique<rendermanager::rendermanagerGlobalState_s>();
  rendermanager::rendermanagerCaptureGlobalState(state.get(), 0, 0, scene, 0);
  state->numPointLights = 0;
  state->screenMaskValid = 0;
  return state;
}

// The model's solid colour and opaque dithering set from the avatar's draw state, on the model and its scenegraph
// instance.
void SetModelColour(model::modelInst_s* model, const avatarInst_s* avatar) {
  scenegraph::scenegraphInst_s* instance = gl::glModelGetScenegraphInst(model);
  const uint32_t colour = ColourWord(avatar->_draw.colour);
  *gl::glModelGetSolidColourEnabled(model) = 1;
  instance->solidColourEnabled = 1;
  *gl::glModelGetSolidColour(model) = colour;
  instance->solidColour = colour;
  const auto dithering = static_cast<uint32_t>(avatar->_draw.useOpaqueDithering);
  instance->useOpaqueDithering = static_cast<uint8_t>(dithering);
  *gl::glModelGetUseOpaqueDithering(model) = dithering;
}

}  // namespace

// XuiClassPinataAvatarViewer_c::_MeTickRotation(this) (the IDB's name): the main lights set for the viewer. With
// lighting the ambient (also the models' ambient) and the directional colour are the viewer's (each replaced first by
// its tweak when that is on); without, the unlit ones. The direction is the viewer's either way (replaced by its tweak
// when the directional tweak is on).
void XuiClassPinataAvatarViewer_c___MeTickRotation(uiXuiAvatarViewer_s* self) {
  light::lightMainWorkspace_s* lights = light::lightMainGetWorkspace();
  if (self->enableLighting != 0) {
    if (g_tweaks.ambientOn != 0) {
      g_lights.ambient = g_tweaks.ambient;
    }
    if (g_tweaks.directionalOn != 0) {
      g_lights.directional = g_tweaks.directional;
    }
    lights->ambientCol = g_lights.ambient;
    lights->modelAmbientCol = g_lights.ambient;
    lights->dirLightCol = g_lights.directional;
  } else {
    lights->ambientCol = g_unlitAmbient;
    lights->modelAmbientCol = g_unlitAmbient;
    lights->dirLightCol = g_unlitDirectional;
  }
  if (g_tweaks.directionalOn != 0) {
    g_lights.direction = g_tweaks.direction;
  }
  lights->dirLightDir = g_lights.direction;
}
DETIP_NATIVE(sub_825B9910, XuiClassPinataAvatarViewer_c___MeTickRotation);

// XuiClassPinataAvatarViewer_c::_MeOnGhouliesTick(this, msg, handled): the avatar made once its bundles are in (and
// the owner told). With an avatar and its model: a plant's journal animated, the input read, the rotation turned on
// (each axis back by a whole turn past one), the animation, colour cycle and lights stepped, and the avatar ticked by
// its scene's step. Then the offscreen target begun and cleared, the model all visible from the camera, the position
// stepped towards its wanted values and the ortho matrix (and its inverse) made the avatar's basis, from the offset
// across (half the current x and z turned by the y rotation; none for animals and helpers), the membranes ticked, an
// animal's accessories ticked, the ortho camera on, the point lights off and the fur on (off for tag 2071). An
// unlocked avatar is drawn in the fur, opaque and transparent passes, the custom draw after each (its scenegraph's fur
// physics after the first). The camera put back from ortho and the target resolved. Always 0.
int32_t XuiClassPinataAvatarViewer_c___MeOnGhouliesTick(uiXuiAvatarViewer_s* self, uiXuiMessage_s* msg, uint32_t* handled) {
  if (self->wantAvatar != 0 && asset::assetDbPackageManagerIsUnitLoaded(&self->bundle.unit) != 0) {
    self->wantAvatar = 0;
    XuiClassPinataAvatarViewer_c___MeCreateAvatar(self, self->tag);
    self->vtable->onAvatarCreated(self);
  }
  if (self->avatar == nullptr) {
    return 0;
  }
  if (self->baseClass == kClassPlant || self->baseClass == kClassTree) {
    support::supportPinataBifJournalTickPlantAnimating(self->avatar, &self->journal);
  }
  model::modelInst_s* model = self->avatar->_model.draw;
  if (model == nullptr) {
    return 0;
  }
  XuiClassPinataAvatarViewer_c___MeProcessPlayerInput(self);
  // The original turns by the whole rotation and steps the membranes a thirtieth of a second every frame; natively
  // both go by the frame's length, so they keep the console's pace at any frame rate.
  const float seconds = frame_rate::FrameSeconds();
  const float frames = frame_rate::ConsoleFrames(seconds);
  const ml::mlVec place = self->autoRotation * frames + self->currentRotation;
  self->currentRotation = place;
  TurnAngle(&self->currentRotation.x, place.x);
  TurnAngle(&self->currentRotation.y, place.y);
  TurnAngle(&self->currentRotation.z, place.z);
  XuiClassPinataAvatarViewer_c___MeTickAnimation(self);
  XuiClassPinataAvatarViewer_c___MeTickColourCycle(self);
  XuiClassPinataAvatarViewer_c___MeTickRotation(self);
  avatarInst_s* avatar = self->avatar;
  avatar->_timer.secs = avatar->_timer.scalar * SceneStep(avatar->scene);
  avatar::_avatarTickInst(self->avatar);
  // The console cleared the rectangle here (colour, depth and stencil; depth to 0 with a floating point depth buffer);
  // natively the offscreen pass is cleared when it is drawn.
  uiOffscreenBegin(reinterpret_cast<const support::supportPinataLabelRect_s*>(self->rect));
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  static const ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};
  gl::glModelSetAllVisible(model, nullptr, 0, camera != nullptr ? &camera->pos : &kOrigin);
  XuiClassPinataAvatarViewer_c___MeInterpolateTowardsWantedValues(self);
  ml::mlVec offset = {0.0f, self->current.y, self->current.z};
  if (self->baseClass == kClassAnimal || self->baseClass == kClassHelper) {
    offset.x = 0.0f;
    offset.z = 0.0f;
  } else {
    const float sine = math::mathSin(static_cast<double>(self->currentRotation.y));
    const float cosine = math::mathCos(static_cast<double>(self->currentRotation.y));
    offset.x = (self->current.x * sine + self->current.z * cosine) * 0.5f;
  }
  const ml::mlMtx44* mtx = gl::glModelCalcOrthoMtxWithOffsetFromOrigin(&self->offsetCorrectionUsed, &offset, &self->currentRotation, self->currentScale);
  avatar = self->avatar;
  if (mtx != &avatar->_mtx.basis) {
    avatar->_mtx.basis = *mtx;
  }
  ml::mlMtx44 inverse;
  d3dx::D3DXMatrixInverse(&inverse, nullptr, mtx);
  self->avatar->_mtx.invBasis = inverse;
  avatar = self->avatar;
  const ml::mlVec modelScale = {avatar->_model.scale.x * avatar->scale.x, avatar->_model.scale.y * avatar->scale.y, avatar->_model.scale.z * avatar->scale.z};
  avatar::avatarModelMembraneTickWithComponents(avatar->_model.draw, gl::glModelGetPose(avatar->_model.draw), &avatar->_model.membraneList, &avatar->_mtx.basis, &avatar->_mtx.invBasis, &modelScale, seconds, 1);
  if (self->baseClass == kClassAnimal) {
    pinataactor::pinataactorAccessoryTick(&pinataactor::PinataActorOf(self->avatar)->accessoryWorkspace);
  }
  cam::meOrthoCameraEnable(render::renderGetDevice());
  render::renderDeviceSetOffscreenView(render::renderGetDevice(), OrthoView());
  light::lightMainGetWorkspace()->pointLightList = nullptr;
  scenegraph::scenegraphDrawStaticWorkspace_s* draw = scenegraph::scenegraphDrawGetWorkspace();
  if (self->tag != kTagNoFur) {
    draw->furLayerJump = kFurLayerJump;
    scenegraph::scenegraphDrawGetWorkspace()->isFurEnabled = 1;
  } else {
    draw->isFurEnabled = 0;
  }
  const std::unique_ptr<rendermanager::rendermanagerGlobalState_s> state = self->unlocked != 0 ? CaptureViewerState() : nullptr;
  if (state != nullptr) {
    const auto* view = reinterpret_cast<const scene::sceneObjDrawView_s*>(state.get());
    SetModelColour(model, self->avatar);
    const auto drawPass = [&](uint32_t pass) {
      {
        const modding::variants::DrawnLook look(self->avatar, self->tag, gl::glModelGetScenegraphInst(model));  // native only: in a mod's look
        const modding::materials::DressedModel dressed(self->avatar, gl::glModelGetScenegraphInst(model));
        gl::glModelDrawWithInvBasisMtx(model, mtx, nullptr, pass, view);
      }
      self->vtable->customDraw(self, mtx, pass, view);
    };
    drawPass(kPassFur);
    // The original passes no captured state here; natively the viewer's draws read the state it captured, so the
    // prepass takes the same one and its tick matches theirs.
    const db::dbModel_s* dbModel = self->avatar->_model.model;
    scenegraph::scenegraphDrawFurPhysicsPrepass(dbModel->runtime->scenegraph, gl::glModelGetScenegraphInst(model), gl::glModelGetPose(model), mtx, render::renderGetDevice(), state.get());
    drawPass(kPassOpaque);
    drawPass(kPassTransparent);
  }
  cam::camMainWorkspace_s* main = cam::camMainGetWorkspace();
  if (main->isOrthoCamera != 0) {
    main->isOrthoCamera = 0;
    main->outputViewportIsDirty = 1;
    main->viewIsDirty = 1;
    main->projIsDirty = 1;
    cam::camMainUpdate(render::renderGetDevice());
  }
  uiOffscreenResolve(render::TextureRef{self->renderTarget});
  return 0;
}
DETIP_NATIVE(sub_825B87C8, XuiClassPinataAvatarViewer_c___MeOnGhouliesTick);

}  // namespace detip::native::ui
