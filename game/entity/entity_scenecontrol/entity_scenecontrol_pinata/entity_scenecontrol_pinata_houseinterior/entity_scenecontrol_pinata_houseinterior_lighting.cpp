// entity_scenecontrol_pinata_houseinterior_lighting, native: the house interiors' pre tiling draws (bedroom 0x823DB760,
// mate room 0x823DD8A8), see the header.
//
// A room is lit by its main point light when that light is a spot (types 1 and 2). With one main light (and always in
// the bedroom) the spot's view and projection become the single shadow buffer's, which job 2 draws (draw mode 5); in the
// mate room with more main lights, the first two spots become the dual buffer's inner and outer, which job 0 draws (draw
// mode 6). Either way the casters are the room's background and its avatars with a model, at radius and height 1000,
// drawn through their avatars.
//
// A point light without a spot casts a cube shadow, which job 1 draws: in mode 5 the first such light after the main
// one (the second light the room's shaders light with), its casters the room's avatars with a model at a distance of
// 1000; and a main light without a spot, its casters at 100. (Such a room draws in mode 4, which no model has, so that
// cube is drawn but nothing reads it, as on the console.)

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_lighting.h"

#include <algorithm>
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

// The render manager's jobs a room spawns: the dual shadow buffers (mode 6), a cube shadow and the single buffer (mode 5).
constexpr uint32_t kJobDualShadow = 0;
constexpr uint32_t kJobCubeShadow = 1;
constexpr uint32_t kJobRegularShadow = 2;

// The point light types: 0 a point light without a spot, 1 and 2 spots, 3 on none of the room's shadows.
constexpr int32_t kPointLightTypeNoSpot = 0;
constexpr int32_t kPointLightTypeSpotFirst = 1;
constexpr int32_t kPointLightTypeAfterSpot = 3;

// What a room's casters are added with: their radius and height, drawn through their avatars, at the normal priority;
// and their distance in a main light's cube shadow, the second light's being kCasterSize.
constexpr float kCasterSize = 1000.0f;
constexpr float kMainCubeCasterSize = 100.0f;

// Which avatars a room's shadow takes: the mate room every avatar with a model, the bedroom only those that have not
// been told to go.
enum class Casters { kWithModel, kWithModelNotRemoved };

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

// The frame's caster list emptied and the room's casters added to it: its background first, then its avatars.
void AddCasters(app::appScene_s* scene, avatar::avatarInst_s* background, Casters which, uint32_t list) {
  light::lightShadowShadowBuffer_s& buffer = light::lightShadowGetShadowBuffers()->buffers[list];
  buffer.shadowCount = 0;
  buffer.lowPriorityShadowCount = 0;
  light::lightShadowShadowBufferAddShadow(background, kCasterSize, kCasterSize, 1, 0, 0, 0, 0, list);
  for (ds::dsLinkedListNode_s* node = LiveNode(app::appSceneGetFirstAvatarNode(scene)); node != nullptr; node = LiveNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (which == Casters::kWithModelNotRemoved && avatar->haveProcessedRemoveMessage != 0) {
      continue;
    }
    if (avatar->_model.draw != nullptr) {
      light::lightShadowShadowBufferAddShadow(avatar, kCasterSize, kCasterSize, 1, 0, 0, 0, 0, list);
    }
  }
}

// A cube shadow drawn from `position` (job 1): the list's cube casters emptied and the room's avatars with a model added
// at `size`, the faces built for the tick and job 1 run and spawned. The faces' build turns the light source to the
// position, which the second light's lookups then measure from.
void DrawCubeShadow(app::appScene_s* scene, const ml::mlVec& position, Casters which, float size, uint32_t list) {
  light::lightShadowGetCubeShadowBuffers()[list].modelCount = 0;
  for (ds::dsLinkedListNode_s* node = LiveNode(app::appSceneGetFirstAvatarNode(scene)); node != nullptr; node = LiveNode(node->nextPtr)) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (which == Casters::kWithModelNotRemoved && avatar->haveProcessedRemoveMessage != 0) {
      continue;
    }
    if (avatar->_model.draw != nullptr) {
      light::lightShadowCubeShadowBufferAddModelToShadowList(avatar, list, size);
    }
  }
  light::lightShadowCubeShadowBufferBuildTransformMatrices(&position, app::appGetTickCount() & 1);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobCubeShadow, 0, 0, nullptr);
}

// The light source the shadows are drawn from turned to a point (the first spot's position in mode 6, the origin in
// mode 5, as the console sets them).
void SetLightSource(const ml::mlVec& source) {
  light::lightShadowGlobalLightSourceOverride_s* const override = light::lightShadowGetGlobalLightSourceOverrideData();
  override->active = 1;
  override->source = source;
}

// Mode 5: the main spot's view and projection made the single buffer's, its casters added and job 2 run and spawned,
// then the scene graph told to read that buffer at full strength; then the second light's cube shadow, when a light
// after the main one has no spot.
void DrawSpotShadow(app::appScene_s* scene, avatar::avatarInst_s* background, Casters which, uint32_t list) {
  const int32_t spot = light::lightMainGetMainPointLightRef(0);
  ml::mlMtx44 view;
  ml::mlMtx44 projection;
  light::lightMainGetSpotViewMatrix(spot, &view);
  light::lightMainGetSpotProjectionMatrix(spot, &projection);
  SetLightSource({0.0f, 0.0f, 0.0f});
  AddCasters(scene, background, which, list);
  light::lightShadowShadowBufferSetTransformMatrices(app::appGetTickCount() & 1, &view, &projection);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobRegularShadow, 0, 0, nullptr);
  ml::mlMtx44 uv;
  light::lightShadowShadowBufferGetUVTransformMatrix(&uv, 0);
  scenegraph::scenegraphDrawSetProjectionDrawModeMtx(&uv);
  scenegraph::scenegraphDrawSetShadowBufferIndex(0);
  scenegraph::scenegraphDrawSetShadowReceivingStrength(1.0f);
  const int32_t second = light::lightShadowCubeShadowFindSecondLight();
  if (second >= 0) {
    ml::mlVec position = {0.0f, 0.0f, 0.0f};
    light::lightMainGetPointLightPosition(second, &position);
    DrawCubeShadow(scene, position, which, kCasterSize, list);
  }
}

// Mode 6: the first two main spots' views and projections made the dual buffer's inner and outer, the casters added and
// job 0 run and spawned.
void DrawDualSpotShadows(app::appScene_s* scene, avatar::avatarInst_s* background, uint32_t list) {
  const int32_t first = light::lightMainGetMainPointLightRef(0);
  const int32_t second = light::lightMainGetMainPointLightRef(1);
  ml::mlVec source = {0.0f, 0.0f, 0.0f};
  light::lightMainGetPointLightPosition(first, &source);
  ml::mlMtx44 views[2];
  ml::mlMtx44 projections[2];
  light::lightMainGetSpotViewMatrix(first, &views[0]);
  light::lightMainGetSpotProjectionMatrix(first, &projections[0]);
  light::lightMainGetSpotViewMatrix(second, &views[1]);
  light::lightMainGetSpotProjectionMatrix(second, &projections[1]);
  SetLightSource(source);
  AddCasters(scene, background, Casters::kWithModel, list);
  light::lightShadowShadowBufferDualSetMatrices(app::appGetTickCount() & 1, &views[0], &projections[0], &views[1], &projections[1]);
  rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobDualShadow, 0, 0, nullptr);
}

// The room's pre tiling draw: nothing without point lights or with a main light of a type the shadows do not take; a
// main light without a spot draws its cube shadow, a spot its shadow buffers.
void DrawRoomShadows(scene::sceneControlObjInst_s* inst, bool mateRoom) {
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
    DrawCubeShadow(inst->scene, position, Casters::kWithModel, kMainCubeCasterSize, list);
    return;
  }
  if (type < kPointLightTypeSpotFirst || type >= kPointLightTypeAfterSpot) {
    return;
  }
  app::appScene_s* const scene = inst->scene;
  avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(scene);
  if (background == nullptr) {
    return;
  }
  if (mateRoom && light::lightMainGetNumMainPointLights() != 1) {
    DrawDualSpotShadows(scene, background, list);
    return;
  }
  DrawSpotShadow(scene, background, mateRoom ? Casters::kWithModel : Casters::kWithModelNotRemoved, list);
}

}  // namespace

void entitySceneControlPinataHouseInteriorBedroom_meInstPreTilingDraw(scene::sceneControlObjInst_s* inst) {
  DrawRoomShadows(inst, false);
}
DETIP_NATIVE(sub_823DB760, entitySceneControlPinataHouseInteriorBedroom_meInstPreTilingDraw);

void entitySceneControlPinataHouseInteriorMateRoom_meInstPreTilingDraw(scene::sceneControlObjInst_s* inst) {
  DrawRoomShadows(inst, true);
}
DETIP_NATIVE(sub_823DD8A8, entitySceneControlPinataHouseInteriorMateRoom_meInstPreTilingDraw);

}  // namespace detip::native::entity::scenecontrol
