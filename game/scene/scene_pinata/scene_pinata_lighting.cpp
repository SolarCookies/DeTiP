// scene_pinata_lighting, native: how the pinata garden lights what it draws: the lighting environment a draw picks from
// the main point light, the shadow each avatar casts, the pre render setup of the garden's scene, backgrounds and
// avatars (the garden's shadow buffer while its diggable ground is drawn in the day pass), the workspace's save data,
// and the directional shadowing pre tiling passes: the sun's shadow of a scene's background and avatars in the single
// shadow buffer, drawn by the render manager's job 2 (draw mode 5) and read by the scene graph at full strength. The
// shops (their slot machine control) take it around the origin, the race around its camera.
//
// Not native: the standard pre tiling pass (0x82541F28, the intro video's), whose point lights without a spot need the
// cube shadow buffers' job, which is not decompiled.

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "game/app/app_access.h"
#include "game/app/app_ticker.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

// The draw modes these callbacks pick.
constexpr uint32_t kDrawModeGardenShadows = 2;
constexpr uint32_t kDrawModeNoPointLight = 4;
constexpr uint32_t kDrawModeOnePointLight = 5;

// The point light types: 0 none, 1 and 2 the shadow casting ones.
constexpr int32_t kPointLightTypeFirstShadow = 1;
constexpr int32_t kPointLightTypeAfterShadow = 3;

// The shadow types an avatar casts.
constexpr uint32_t kShadowNone = 0;
constexpr uint32_t kShadowBlob = 2;
constexpr uint32_t kShadowPointLight = 3;

// The garden's background (a pinatabg) and the scene's lighting pass that draws the garden's shadows (1, the day's).
constexpr uint32_t kObjDefPinataBg = 23;
constexpr uint32_t kLightingPassDay = 1;

// The avatar passes that receive the garden's shadows.
constexpr uint32_t kShadowReceivingPasses = 3;

constexpr float kShadowScale = 0.63f;       // 0x8216135C
constexpr float kShadowDistance = 200.0f;   // 0x8212D02C
constexpr float kReceivingStrength = 0.7f;  // 0x8204E438
constexpr float kKernelScale = 2.0f;        // 0x820E6F80

// The directional shadowing passes: the render manager's job that draws the single shadow buffer, the casters' radius
// and height, how far back along the light its eye is and the buffer's size, near pull back and depth (the shops'
// around the origin, the race's around its camera).
constexpr uint32_t kJobRegularShadow = 2;
constexpr float kCasterSize = 1000.0f;               // 0x82161168
constexpr float kShopLightDistance = -1000.0f;       // 0x8210AA08
constexpr float kShopShadowSize = 200.0f;            // 0x8212D02C
constexpr float kRaceLightDistance = -2000.0f;       // 0x82161BE0
constexpr float kRaceShadowSize = 3000.0f;           // 0x82161BD8
constexpr float kRaceShadowPullBackAndDepth = 1900.0f;  // 0x82161BDC

// The garden's shadows can be on: the garden (null when there is none) has a size above 0 and its scene's first
// background is the garden's background with a diggable surface.
bool GardenShadowsPossible(const garden::gardenMain_s* garden) {
  if (garden == nullptr) {
    return false;
  }
  if (!(static_cast<float>(garden::gardenMainGetSize(garden)) > 0.0f)) {
    return false;
  }
  const avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background == nullptr) {
    return false;
  }
  return reinterpret_cast<const obj::objInst_s*>(background)->defId == kObjDefPinataBg && avatar::avatarInstGetDiggableSurface(background) != nullptr;
}

// The garden of an avatar's scene, null without a scene.
const garden::gardenMain_s* SceneGarden(const app::appScene_s* scene) {
  return scene != nullptr ? scene->game->garden.get() : nullptr;
}

// Whether the scene is drawn in its day lighting pass.
bool InDayPass(const app::appScene_s* scene) {
  return scene->light.valid == kLightingPassDay;
}

// The type of a point light (0 for none).
int32_t PointLightType(int32_t ref) {
  const light::lightMainPointLight_s* const light = light::meGetPointLight(ref);
  return light != nullptr ? light->type : 0;
}

ds::dsLinkedListNode_s* LiveNode(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

// The sun's shadow in the single buffer: the light source put at `eye`, this tick's caster list emptied and filled with
// the scene's first background (its visibility test skipped when asked) and every live avatar with a model, the
// buffer's matrices looking from `eye` at `at`, job 2 run and spawned, and the scene graph told to read the buffer at
// full strength.
void DrawDirectionalShadow(app::appScene_s* scene, const ml::mlVec& eye, const ml::mlVec& at, float size, float pullBack, float depth, uint32_t backgroundSkipsVisibility) {
  const uint32_t list = app::appGetTickCount() & 1;
  light::lightShadowSetShadowCasterListIndex(list);
  light::lightShadowGlobalLightSourceOverride_s* const override = light::lightShadowGetGlobalLightSourceOverrideData();
  override->active = 1;
  override->source = eye;
  light::lightShadowShadowBuffer_s& buffer = light::lightShadowGetShadowBuffers()->buffers[list];
  buffer.shadowCount = 0;
  buffer.lowPriorityShadowCount = 0;
  if (avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(scene)) {
    light::lightShadowShadowBufferAddShadow(background, kCasterSize, kCasterSize, 1, 0, 0, 0, backgroundSkipsVisibility, list);
  }
  for (ds::dsLinkedListNode_s* node = LiveNode(app::appSceneGetFirstAvatarNode(scene)); node != nullptr; node = LiveNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->_model.draw != nullptr) {
      light::lightShadowShadowBufferAddShadow(avatar, kCasterSize, kCasterSize, 1, 0, 0, 0, 0, list);
    }
  }
  light::lightShadowShadowBufferBuildTransformMatrices(&eye, &at, list, size, pullBack, depth);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobRegularShadow, 0, 0, nullptr);
  ml::mlMtx44 uv;
  light::lightShadowShadowBufferGetUVTransformMatrix(&uv, 0);
  scenegraph::scenegraphDrawSetProjectionDrawModeMtx(&uv);
  scenegraph::scenegraphDrawSetShadowBufferIndex(0);
  scenegraph::scenegraphDrawSetShadowReceivingStrength(1.0f);
}

// A point `distance` along the sun's direction from `from`.
ml::mlVec AlongLight(const ml::mlVec& from, float distance) {
  const ml::mlVec& dir = light::lightMainGetWorkspace()->dirLightDir;
  return from + dir * distance;
}

}  // namespace

// meSelectLightingEnvironment(): the draw mode of the main point light: 0 without one, 4 when its type is none, 5 for a
// shadow casting type with one main point light and 6 with more, 0 for any other type.
uint32_t meSelectLightingEnvironment() {
  if (light::lightMainGetMainPointLightRef(0) < 0) {
    return 0;
  }
  int32_t ref = 0;
  if (light::lightMainGetMainPointLightRef(0) >= 0) {
    ref = light::lightMainGetMainPointLightRef(0);
  }
  const uint32_t type = static_cast<uint32_t>(PointLightType(ref));
  if (type < static_cast<uint32_t>(kPointLightTypeFirstShadow)) {
    return kDrawModeNoPointLight;
  }
  if (type >= static_cast<uint32_t>(kPointLightTypeAfterShadow)) {
    return 0;
  }
  const uint32_t lights = static_cast<uint32_t>(light::lightMainGetNumMainPointLights());
  return kDrawModeOnePointLight + (lights - 1 != 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_82543220, meSelectLightingEnvironment);

// scenePinataLightingPreRenderSetupCallback(scene, mode): the scene's draw mode: the garden's shadows in the day pass,
// else the main point light's lighting environment.
void scenePinataLightingPreRenderSetupCallback(app::appScene_s* scene, uint32_t* mode) {
  if (GardenShadowsPossible(scene->game->garden) && InDayPass(scene)) {
    *mode = kDrawModeGardenShadows;
    return;
  }
  *mode = meSelectLightingEnvironment();
}
DETIP_NATIVE(sub_82534AB8, scenePinataLightingPreRenderSetupCallback);

// scenePinataLightingShadowTypeCallback(avatar, inGarden, type, flag, scale, distance): the shadow an avatar casts.
// Outside the garden it follows the main point light (type 3 for a light of no type, 2 for a shadow casting one, else
// none); in the garden it goes by the avatar's type.
void scenePinataLightingShadowTypeCallback(avatar::avatarInst_s* avatar, uint32_t inGarden, uint32_t* type, uint32_t* flag, float* scale, float* distance) {
  *distance = 0.0f;
  if (inGarden == 0) {
    int32_t ref = light::lightMainGetMainPointLightRef(0);
    ref = std::max(ref, 0);
    const ds::dsList_s* const lights = light::lightMainGetWorkspace()->pointLightList;
    if (lights == nullptr || lights->listSize == 0) {
      *type = kShadowNone;
      return;
    }
    const uint32_t lightType = static_cast<uint32_t>(PointLightType(ref));
    *flag = 0;
    if (lightType < static_cast<uint32_t>(kPointLightTypeFirstShadow)) {
      *type = kShadowPointLight;
      *scale = 1.0f;
    } else if (lightType >= static_cast<uint32_t>(kPointLightTypeAfterShadow)) {
      *type = kShadowNone;
    } else {
      *type = kShadowBlob;
      *scale = 1.0f;
    }
    return;
  }
  switch (avatar::avatarInstGetType(avatar)) {
    case 5: {
      // The guest reads the flag at guest address 956 without a stats unit; natively the accessor is given null.
      const stats::statsManagerUnit_s* const stats = avatar::avatarInstGetObjectStatsUnit(avatar);
      const stats::statsCommon_s* const data = stats != nullptr ? stats->common.get() : nullptr;
      const uint32_t castsShadow = stats::statsCommonGetCastsShadow(data);
      *flag = 0;
      if (castsShadow == 0) {
        *type = kShadowNone;
        return;
      }
      *type = kShadowBlob;
      *scale = kShadowScale;
      return;
    }
    case 6:
    case 18:
    case 27:
      *type = kShadowBlob;
      *flag = 1;
      *scale = kShadowScale;
      return;
    case 7:
    case 24:
      *flag = 0;
      *type = kShadowNone;
      return;
    case 12:
    case 16:
    case 17:
    case 21:
    case 28:
    case 35:
      *type = kShadowBlob;
      *flag = 0;
      *scale = kShadowScale;
      *distance = kShadowDistance;
      return;
    default:
      *type = kShadowBlob;
      *flag = 0;
      *scale = 1.0f;
      return;
  }
}
DETIP_NATIVE(sub_825419F8, scenePinataLightingShadowTypeCallback);

// scenePinataLightingBackgroundPreRenderSetupCallback(background): a background drawn in the day pass in the garden
// draws with the garden's shadow buffer at full strength, else with the main point light's lighting environment.
void scenePinataLightingBackgroundPreRenderSetupCallback(avatar::avatarInst_s* background) {
  const app::appScene_s* const scene = avatar::avatarInstGetScene(background);
  if (GardenShadowsPossible(SceneGarden(scene)) && InDayPass(scene)) {
    scenegraph::scenegraphDrawSetDrawMode(static_cast<int32_t>(kDrawModeGardenShadows));
    scenegraph::scenegraphDrawGetWorkspace()->curShadowBuffer = 1;
    scenegraph::scenegraphDrawGetWorkspace()->shadowReceivingStrength = 1.0f;
    scenegraph::scenegraphDrawGetWorkspace()->shadowKernelScale = 1.0f;
    return;
  }
  const uint32_t mode = meSelectLightingEnvironment();
  scenegraph::scenegraphDrawGetWorkspace()->drawMode = static_cast<int32_t>(mode);
}
DETIP_NATIVE(sub_82541C98, scenePinataLightingBackgroundPreRenderSetupCallback);

// scenePinataLightingAvatarPreRenderSetupCallback(avatar, pass): an avatar drawn in the day pass in the garden in pass 1
// or 2 receives the garden's shadows (strength 0.7, kernel scale 2), else draws with the main point light's lighting
// environment.
void scenePinataLightingAvatarPreRenderSetupCallback(avatar::avatarInst_s* avatar, uint32_t pass) {
  const app::appScene_s* const scene = avatar::avatarInstGetScene(avatar);
  if (GardenShadowsPossible(SceneGarden(scene)) && (pass & kShadowReceivingPasses) != 0 && InDayPass(scene)) {
    scenegraph::scenegraphDrawSetDrawMode(static_cast<int32_t>(kDrawModeGardenShadows));
    scenegraph::scenegraphDrawGetWorkspace()->shadowReceivingStrength = kReceivingStrength;
    scenegraph::scenegraphDrawGetWorkspace()->shadowKernelScale = kKernelScale;
    return;
  }
  const uint32_t mode = meSelectLightingEnvironment();
  scenegraph::scenegraphDrawGetWorkspace()->drawMode = static_cast<int32_t>(mode);
}
DETIP_NATIVE(sub_82541DE0, scenePinataLightingAvatarPreRenderSetupCallback);

// scenePinataLightingWorkspace_Serialise(stream, workspace): the workspace's mode. Returns 1.
int32_t scenePinataLightingWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataLightingWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(scenePinataLightingWorkspace_s));
  RWInt(stream, &workspace->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_825432D0, scenePinataLightingWorkspace_Serialise);

// scenePinataLightingDirectionalShadowingPreTilingPass(scene): the sun's shadow around the origin, its eye 1000 back
// along the light, over 200 units (the shops' slot machine control's pre tiling draw).
void scenePinataLightingDirectionalShadowingPreTilingPass(app::appScene_s* scene) {
  const ml::mlVec origin = {0.0f, 0.0f, 0.0f};
  DrawDirectionalShadow(scene, AlongLight(origin, kShopLightDistance), origin, kShopShadowSize, kShopShadowSize, kShopShadowSize, 0);
}
DETIP_NATIVE(sub_82542908, scenePinataLightingDirectionalShadowingPreTilingPass);

// scenePinataLightingDirectionalShadowingPreTilingPassEx(scene, focus, radius): the sun's shadow around the focus, its
// eye 2000 back along the light, over 3000 units, the background's visibility test skipped (the race's pre tiling draw).
// The radius the race passes (1500, in f1) is never read: the original loads its own sizes.
void scenePinataLightingDirectionalShadowingPreTilingPassEx(app::appScene_s* scene, const ml::mlVec* focus, [[maybe_unused]] float radius) {
  DrawDirectionalShadow(scene, AlongLight(*focus, kRaceLightDistance), *focus, kRaceShadowSize, kRaceShadowPullBackAndDepth, kRaceShadowPullBackAndDepth, 1);
}
DETIP_NATIVE(sub_82542D88, scenePinataLightingDirectionalShadowingPreTilingPassEx);

// The callback each avatar's draw asks how to light the avatar (the guest's word at 0x82C4EAD8), which
// sceneMainPinataConstruct sets to scenePinataLightingAvatarPreRenderSetupCallback. Native only: the guest reads it
// inline.
Fn<sceneAvatarPreRenderFunc>& sceneAvatarPreRenderCallback() {
  static Fn<sceneAvatarPreRenderFunc> callback;
  return callback;
}

}  // namespace detip::native::scene
