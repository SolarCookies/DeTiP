// entity_scenecontrol_pinata_competitionshow_lighting, native: the judged show's pre tiling draw (0x823B8698), the scene
// pass at +0xB4 of its class table, which draws the shadow buffers of the show's spot lights before the frame's tiling.
//
// The show is lit by its main point light when that light is a spot (types 1 and 2). With one main light the spot's
// view and projection become the single shadow buffer's (draw mode 5) and the scene graph is told to read it at full
// strength; with more, the first two spots become the dual buffer's inner and outer (draw mode 6). Either way the light
// source is put at the first spot's position, and the casters are the show's background (when it has one) and its
// avatars with a model, at radius and height 1000, drawn through their avatars. A point light without a spot casts a
// cube shadow: in mode 5 the first such light after the main one, its casters the show's avatars with a model at a
// distance of 1000, and a main light without a spot, at 100.
//
// One difference from the console, as the house interiors have it (entity_scenecontrol_pinata_houseinterior_
// lighting.cpp): the console drew the single buffer and the cube shadow at once on the game thread
// (lightShadowShadowBufferRender and lightShadowCubeShadowBufferRender with the device) and always into caster list 0.
// Natively draws are recorded by the render manager's jobs, so the single buffer is job 2's and the cube shadow job 1's,
// run and spawned as the rooms' are, and the caster list is the tick's parity (0 when the render manager is synced), so
// the game thread never refills the list a running job reads.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow_lighting.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/app/app_ticker.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_control_types.h"
#include "game/scenegraph/scenegraph.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The render manager's jobs the show spawns: the dual shadow buffers (mode 6), a cube shadow and the single buffer (mode 5).
constexpr uint32_t kJobDualShadow = 0;
constexpr uint32_t kJobCubeShadow = 1;
constexpr uint32_t kJobRegularShadow = 2;

// The point light types: 0 a point light without a spot, 1 and 2 spots, 3 and above on none of the show's shadows.
constexpr int32_t kPointLightTypeNoSpot = 0;
constexpr int32_t kPointLightTypeSpotFirst = 1;
constexpr int32_t kPointLightTypeAfterSpot = 3;

// What the show's casters are added with: their radius and height (0x82161168), drawn through their avatars, at the
// normal priority. The single buffer is read at full strength (0x8215C734).
constexpr float kCasterSize = 1000.0f;
constexpr float kReceivingStrength = 1.0f;

// A cube caster's distance in a main light's cube shadow; the second light's is kCasterSize.
constexpr float kMainCubeCasterSize = 100.0f;

// The type of a point light, 0 without one.
int32_t PointLightType(int32_t ref) {
  const light::lightMainPointLight_s* const light = light::meGetPointLight(ref);
  return light != nullptr ? light->type : 0;
}

// The node itself or the next one whose avatar is not being deleted (in the scene's delete list), null when none is.
ds::dsLinkedListNode_s* LiveNode(ds::dsLinkedListNode_s* node) {
  while (node != nullptr && avatar::avatarInstFromListNode(node)->deleteListNode.prevPtr != nullptr) {
    node = node->nextPtr;
  }
  return node;
}

// The list's casters emptied, then the show's background (when there is one) and every live avatar with a model added.
void AddCasters(app::appScene_s* scene, avatar::avatarInst_s* background, uint32_t list) {
  light::lightShadowShadowBuffer_s& buffer = light::lightShadowGetShadowBuffers()->buffers[list];
  buffer.shadowCount = 0;
  buffer.lowPriorityShadowCount = 0;
  if (background != nullptr) {
    light::lightShadowShadowBufferAddShadow(background, kCasterSize, kCasterSize, 1, 0, 0, 0, 0, list);
  }
  for (ds::dsLinkedListNode_s* node = LiveNode(app::appSceneGetFirstAvatarNode(scene)); node != nullptr; node = LiveNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->_model.draw != nullptr) {
      light::lightShadowShadowBufferAddShadow(avatar, kCasterSize, kCasterSize, 1, 0, 0, 0, 0, list);
    }
  }
}

// A cube shadow drawn from `position` (job 1): the list's cube casters emptied and the show's live avatars with a model
// added at `size`, the faces built for the tick and job 1 run and spawned.
void DrawCubeShadow(app::appScene_s* scene, const ml::mlVec& position, float size, uint32_t list) {
  light::lightShadowGetCubeShadowBuffers()[list].modelCount = 0;
  for (ds::dsLinkedListNode_s* node = LiveNode(app::appSceneGetFirstAvatarNode(scene)); node != nullptr; node = LiveNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->_model.draw != nullptr) {
      light::lightShadowCubeShadowBufferAddModelToShadowList(avatar, list, size);
    }
  }
  light::lightShadowCubeShadowBufferBuildTransformMatrices(&position, app::appGetTickCount() & 1);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobCubeShadow, 0, 0, nullptr);
}

// The shadows' light source put at the first main spot's position.
void SetLightSourceAtFirstSpot() {
  ml::mlVec source = {0.0f, 0.0f, 0.0f};
  light::lightMainGetPointLightPosition(light::lightMainGetMainPointLightRef(0), &source);
  light::lightShadowGlobalLightSourceOverride_s* const override = light::lightShadowGetGlobalLightSourceOverrideData();
  override->active = 1;
  override->source = source;
}

// Mode 5: the main spot's view and projection made the single buffer's, its casters added and job 2 run and spawned,
// then the scene graph told to read that buffer at full strength, and the second light's cube shadow drawn when a light
// after the main one has no spot. Nothing without a background.
void DrawSpotShadow(app::appScene_s* scene, uint32_t list) {
  avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(scene);
  if (background == nullptr) {
    return;
  }
  const int32_t spot = light::lightMainGetMainPointLightRef(0);
  SetLightSourceAtFirstSpot();
  ml::mlMtx44 view;
  ml::mlMtx44 projection;
  light::lightMainGetSpotViewMatrix(spot, &view);
  light::lightMainGetSpotProjectionMatrix(spot, &projection);
  AddCasters(scene, background, list);
  light::lightShadowShadowBufferSetTransformMatrices(list, &view, &projection);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobRegularShadow, 0, 0, nullptr);
  ml::mlMtx44 uv;
  light::lightShadowShadowBufferGetUVTransformMatrix(&uv, 0);
  scenegraph::scenegraphDrawSetProjectionDrawModeMtx(&uv);
  scenegraph::scenegraphDrawSetShadowBufferIndex(0);
  scenegraph::scenegraphDrawSetShadowReceivingStrength(kReceivingStrength);
  const int32_t second = light::lightShadowCubeShadowFindSecondLight();
  if (second >= 0) {
    ml::mlVec position = {0.0f, 0.0f, 0.0f};
    light::lightMainGetPointLightPosition(second, &position);
    DrawCubeShadow(scene, position, kCasterSize, list);
  }
}

// Mode 6: the first two main spots' views and projections made the dual buffer's inner and outer, the casters added and
// job 0 run and spawned.
void DrawDualSpotShadows(app::appScene_s* scene, uint32_t list) {
  const int32_t first = light::lightMainGetMainPointLightRef(0);
  const int32_t second = light::lightMainGetMainPointLightRef(1);
  ml::mlMtx44 views[2];
  ml::mlMtx44 projections[2];
  SetLightSourceAtFirstSpot();
  light::lightMainGetSpotViewMatrix(first, &views[0]);
  light::lightMainGetSpotProjectionMatrix(first, &projections[0]);
  light::lightMainGetSpotViewMatrix(second, &views[1]);
  light::lightMainGetSpotProjectionMatrix(second, &projections[1]);
  AddCasters(scene, app::appSceneGetFirstBackground(scene), list);
  light::lightShadowShadowBufferDualSetMatrices(app::appGetTickCount() & 1, &views[0], &projections[0], &views[1], &projections[1]);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobDualShadow, 0, 0, nullptr);
}

}  // namespace

void entitySceneControlPinataCompetitionShow_meInstPreTilingDraw(scene::sceneControlObjInst_s* inst) {
  const ds::dsList_s* const lights = light::lightMainGetWorkspace()->pointLightList;
  if (lights == nullptr || lights->listSize == 0) {
    return;
  }
  const uint32_t list = rendermanager::rendermanagerGetSyncFlags()->synced != 0 ? 0 : app::appGetTickCount() & 1;
  light::lightShadowSetShadowCasterListIndex(list);
  const int32_t type = PointLightType(light::lightMainGetMainPointLightRef(0));
  if (type == kPointLightTypeNoSpot) {
    ml::mlVec position = {0.0f, 0.0f, 0.0f};
    light::lightMainGetPointLightPosition(std::max(light::lightMainGetMainPointLightRef(0), 0), &position);
    DrawCubeShadow(inst->scene, position, kMainCubeCasterSize, list);
    return;
  }
  if (type < kPointLightTypeSpotFirst || type >= kPointLightTypeAfterSpot) {
    return;
  }
  if (light::lightMainGetNumMainPointLights() == 1) {
    DrawSpotShadow(inst->scene, list);
  } else {
    DrawDualSpotShadows(inst->scene, list);
  }
}
DETIP_NATIVE(sub_823B8698, entitySceneControlPinataCompetitionShow_meInstPreTilingDraw);

}  // namespace detip::native::entity::scenecontrol
