// rendermanager_capture, native: what the main pass's jobs draw and with what. The view's draw list built each frame,
// the render state a job is handed (the camera, the lights, the clock, as they are when it is spawned), the job's
// command buffers, and the handing over itself: last tick's command buffer run, this tick's job spawned.
//
// Converted from the IDB (0x82256D08, 0x82256EE8, 0x82257A00, 0x82256250, 0x82257708). A command buffer is natively the
// list of records its job made (game/render/render_command_buffer.h), so the tiles' replays and their predication are
// gone, and a job's buffers are made when the job first needs them.

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>

#include "core/native.h"
#include "core/profile.h"
#include "game/app/app_main_ida.h"
#include "game/app/app_ticker.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cam/cam_pending.h"
#include "game/cam/cam_types.h"
#include "game/cursor/cursor_types.h"
#include "game/draw/draw.h"
#include "game/ds/ds_types.h"
#include "game/garden/garden_access.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/ml/ml_mtx.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_cursor_light.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scene/scene_types.h"
#include "game/video/video.h"
#include "game/weather/weather.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::rendermanager {

namespace {

// A slot's job records are 3143 words apart (the size of a scene's render manager).
constexpr size_t kSlotBytes = 3143 * 4;

// The fields of view the wide projection is made with, and the sun's distance along its direction.
constexpr float kWideFovScale = 1.2f;
constexpr float kSunDistance = -1900.0f;

// The garden clock's seconds as a share of the day.
constexpr float kDaysPerSecond = 1.0f / 86400.0f;

// A point light's reach, of its radius.
constexpr float kPointLightReach = 0.8f;

constexpr int32_t kSceneModePlaying = 1;

// The colour and the blend an object's juice starts each tick with.
constexpr uint32_t kPlainColour = 0xFFFFFFFFu;
constexpr float kPlainBlend = 1.0f / 255.0f;

rendermanagerJobRecord_s& Record(scene::sceneRenderManagerWorkspace_s* manager, uint32_t slot, uint32_t type) {
  return reinterpret_cast<rendermanagerJobRecords_s*>(reinterpret_cast<uint8_t*>(manager) + slot * kSlotBytes)->types[type];
}

ml::mlMtx44 Transposed(const ml::mlMtx44& m) {
  ml::mlMtx44 out;
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out.m[r][c] = m.m[c][r];
    }
  }
  return out;
}

// An object put at the end of a list; nothing past its last unit, where the console wrote over the count.
void AddUnit(rendermanagerRenderList_s* list, avatar::avatarInst_s* object) {
  if (static_cast<uint32_t>(list->count) >= kRenderListUnits) {
    return;
  }
  rendermanagerRenderUnit_s& unit = list->units[list->count++];
  unit.enabled = 1;
  unit.object = object;
  unit.data = object->_threadStateContainer.state.get();
}

// The colour an object's juice gives it this tick put on it (its fade out of the camera's way, a tag's or a tool's
// tint), then the juice's back to plain white, whole and hardly blended, for the next tick to change, unless it keeps
// its colour. What wants an object see through says so every tick; the lowest fade asked for wins.
void ApplyJuiceColour(avatar::avatarInst_s* object) {
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(object->_teamData.get());
  if (juice == nullptr) {
    return;
  }
  pinatajuice::pinatajuiceColourApply(juice);
  pinatajuice::pinatajuiceColour_s& colour = juice->colour;
  if (colour.persistentRGB == 0) {
    colour.rgb = kPlainColour;
    colour.alpha = 1.0f;
    colour.blend = kPlainBlend;
    colour.useOpaqueDithering = 0;
  }
}

// The scene's point lights in their order (the main one first), as a job's draws read them: where each is with its
// reach (its radius scaled as its placement is, times 0.8), its colour, its keyframed intensity now, that radius, its
// type and whether it is on. A light the order no longer names keeps only its position, zero. A garden cursor's pool
// (one `lights` holds) is marked for the renderer (rendermanager_cursor_light.h).
void CapturePointLights(const scene::sceneLightWorkspace_s* lights, float seconds, rendermanagerPointLights_s* out, int32_t* count) {
  *count = light::lightMainGetNumPointLights();
  for (int32_t i = 0; i < std::min<int32_t>(*count, kGlobalStatePointLights); ++i) {
    const int32_t ref = light::lightMainGetOrderedPointLightRef(i);
    out->ref[i] = ref;
    if (ref < 0) {
      continue;
    }
    ml::mlVec position;
    light::lightMainGetPointLightPosition(ref, &position);
    const float radius = light::lightMainGetPointLightRadius(ref);
    out->positionAndReach[i] = {position.x, position.y, position.z, radius * kPointLightReach};
    if (const light::lightMainPointLight_s* const light = light::meGetPointLight(ref); light != nullptr) {
      out->colour[i] = light->col;
      if (rendermanagerCursorLightNoted(lights, ref)) {
        out->colour[i].w = kCursorLightMark;
      }
      out->enabled[i] = static_cast<int32_t>(light->enabled);
    }
    out->type[i] = light::lightMainGetPointLightType(ref);
    out->radius[i] = radius;
    out->intensity[i] = light::lightMainGetPointLightKeyframedIntensity(ref, seconds);
  }
}

}  // namespace

rendermanagerRenderList_s* rendermanagerGetRenderList(const scene::sceneRenderManagerWorkspace_s* manager, uint32_t view, uint32_t parity) {
  using Key = std::tuple<const scene::sceneRenderManagerWorkspace_s*, uint32_t, uint32_t>;
  static std::mutex* const mutex = new std::mutex();
  static auto* const lists = new std::map<Key, std::unique_ptr<rendermanagerRenderList_s>>();
  const std::lock_guard lock(*mutex);
  std::unique_ptr<rendermanagerRenderList_s>& list = (*lists)[Key{manager, view, parity}];
  if (list == nullptr) {
    list = std::make_unique<rendermanagerRenderList_s>();
  }
  return list.get();
}

// rendermanagerSystemCommonGenerateRenderList(manager, scene, sceneList, cameraList, view): the view's list of this
// tick's parity filled: the camera list's objects the view sees (sorted by distance before, their visibility bit kept),
// each with its juice's colour put on it first, then every object of the scene's list. The caller empties the list's
// count first on the console; natively the lists are this module's, so they are emptied here.
void rendermanagerSystemCommonGenerateRenderList(scene::sceneRenderManagerWorkspace_s* manager, [[maybe_unused]] app::appScene_s* scene, ds::dsLinkedListNode_s* sceneList, ds::dsLinkedListNode_s* cameraList, uint32_t view) {
  DETIP_ZONE("rendermanagerSystemCommonGenerateRenderList");
  rendermanagerRenderList_s* const list = rendermanagerGetRenderList(manager, view, app::appGetTickCount() & 1);
  list->count = 0;
  const uint32_t viewBit = 1u << view;
  scene::sceneObjDrawParams_s seen{};
  seen.view = view;
  for (ds::dsLinkedListNode_s* node = cameraList->nextPtr; node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const object = avatar::avatarInstFromDrawCameraNode(node, view);
    ApplyJuiceColour(object);
    if (avatar::avatarIsVisible(object, reinterpret_cast<const scene::sceneObjDrawView_s*>(&seen)) != 0) {
      object->_draw.visibilityFlags |= viewBit;
      AddUnit(list, object);
    } else {
      object->_draw.visibilityFlags &= ~viewBit;
    }
  }
  for (ds::dsLinkedListNode_s* node = sceneList->nextPtr; node != nullptr; node = node->nextPtr) {
    AddUnit(list, avatar::avatarInstFromSceneListNode(node));
  }
}
DETIP_NATIVE(sub_82256D08, rendermanagerSystemCommonGenerateRenderList);

// rendermanagerCaptureGlobalState(state, parity, parity2, scene, withDrawMode): the render state a job draws with, as
// it is now. Not captured natively yet, and zero: the cube shadow's faces (its pass is not drawn).
void rendermanagerCaptureGlobalState(rendermanagerGlobalState_s* state, uint32_t parity, uint32_t parity2, app::appScene_s* scene, uint32_t withDrawMode) {
  std::memset(state, 0, sizeof(*state));
  cam::camMainWorkspace_s& camera = *cam::camMainGetWorkspace();
  camera.viewIsDirty = 1;
  camera.projIsDirty = 1;
  cam::camMainUpdate(render::renderGetDevice());
  state->matrices[kGlobalStateView] = camera.viewMtx;
  state->matrices[kGlobalStateProjection] = camera.projMtx;
  const cam::camVirt_s* const viewed = camera.virtCam;
  if (viewed != nullptr) {
    ml::mlMtx44 wide;
    ml::mlMtxPerspective(&wide, camera.fovY * kWideFovScale, cam::camMainGetAspectRatio(), viewed->nearDist, viewed->farDist);
    state->matrices[kGlobalStateWideProjection] = Transposed(wide);
    state->cameraPosition = viewed->pos;
    state->nearDist = viewed->nearDist;
    state->farDist = viewed->farDist;
    state->aspect = cam::camMainGetAspectRatio();  // natively the window's shape (cam_main.cpp), as the projection is
    state->screenRatio = viewed->screenRatio;
    state->screenDist = viewed->screenDist;
  }
  const light::lightShadowShadowBuffer_s& shadows = light::lightShadowGetShadowBuffers()->buffers[parity2];
  state->matrices[kGlobalStateShadowView] = shadows.view;
  state->matrices[kGlobalStateShadowProjection] = shadows.projection;
  const light::lightShadowShadowBufferDual_s& dual = *light::lightShadowGetShadowBufferDual();
  const light::lightShadowShadowBufferDualSlot_s& dualSlot = dual.slots[parity2];
  state->matrices[kGlobalStateDualShadowViews] = dualSlot.innerView;
  state->matrices[kGlobalStateDualShadowViews + 1] = dualSlot.outerView;
  state->matrices[kGlobalStateDualShadowProjections] = dualSlot.innerProjection;
  state->matrices[kGlobalStateDualShadowProjections + 1] = dualSlot.outerProjection;
  state->shadowFocusPoint = dual.focusPoint;
  CapturePointLights(&scene->light, scene->timer.elapsedSecs, &state->pointLights, &state->numPointLights);
  // The second point light's orientation (a room's gobo light, draw mode 5), the identity with fewer lights.
  const ml::mlMtx44* const orientation = light::lightMainGetNumPointLights() > 1 ? light::lightMainGetPointLightOrientationMatrixPtr(light::lightMainGetOrderedPointLightRef(1)) : nullptr;
  if (orientation != nullptr) {
    state->secondaryLightOrientation = *orientation;
  } else {
    ml::mlMtxIdentity(&state->secondaryLightOrientation);
  }
  state->viewDirection = camera.dirVec;
  state->frustum = camera.clipFrustum;
  state->fovY = camera.fovY;
  cam::meUpdateOutputViewport();
  state->viewport[0] = camera.outputViewport.x;
  state->viewport[1] = camera.outputViewport.y;
  state->viewport[2] = camera.outputViewport.w;
  state->viewport[3] = camera.outputViewport.h;

  const light::lightMainWorkspace_s& light = *light::lightMainGetWorkspace();
  state->sunDirection = light.dirLightDir;
  state->ambient = light.ambientCol;
  state->modelAmbient = light.modelAmbientCol;
  state->sunColour = light.dirLightCol;
  light::lightShadowGlobalLightSourceOverride_s* const source = light::lightShadowGetGlobalLightSourceOverrideData();
  if (source->active == 0) {
    source->source = light.dirLightDir * kSunDistance;
  }
  state->sunPosition = source->source;
  post::postGetDarknessTint(&state->darknessTint[0], &state->darknessTint[1]);
  state->fogColour = light.fogCol;
  state->fogOpacity = light.fogOpacity;
  state->fogNear = light.fogNearDist;
  state->fogFar = light.fogFarDist;

  state->commandParity = parity;
  state->listParity = parity2;
  state->tick = app::appGetTickCount();
  state->toggleIndex = scene->toggleIndex;
  state->poseBuffer = scene->poseIndex;
  state->sceneSecs = scene->timer.elapsedSecs;
  state->sceneDelta = scene->timer.pauseTimer > 0.0f ? 0.0f : scene->timer.scale * app::appGetDeltaTick();
  state->membranesPaused = scene->mode != kSceneModePlaying ? 1u : 0u;
  std::memcpy(&state->screenMaskValid, scene->postParams, sizeof(state->screenMaskValid));
  static_assert(sizeof(ml::mlFloatColour_s) == sizeof(state->skyAmbient));
  weather::weatherGetSkyAmbient(&scene->weather, reinterpret_cast<ml::mlFloatColour_s*>(&state->skyAmbient));
  const garden::gardenMain_s* const garden = scene->game != nullptr ? scene->game->garden.get() : nullptr;
  if (garden != nullptr && garden->time != nullptr) {
    state->dayFraction = garden::gardenMainGetTimeSecs(garden) * kDaysPerSecond;
  }
  if (const cursor::cursorInst_s* const shown = scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr; shown != nullptr) {
    state->cursorPosition = shown->position;
  }
  if (withDrawMode != 0 && scene->doneCallback != nullptr) {
    uint32_t mode = 0;
    scene->doneCallback(scene, &mode);
    state->drawMode = static_cast<int32_t>(mode);
  }
  state->floatingPointDepth = static_cast<uint32_t>(video::videoMainGetWorkspace()->reversedDepth);
}
DETIP_NATIVE(sub_82256EE8, rendermanagerCaptureGlobalState);

// rendermanagerEnsureCommandBuffers(manager, slot, type, scene): the job's command buffers, one a tick parity, made when
// it has none. (The console sized them by the job and the scene; the screen mask's, job 6, are its manager's.)
void rendermanagerEnsureCommandBuffers(scene::sceneRenderManagerWorkspace_s* manager, uint32_t slot, uint32_t type, [[maybe_unused]] app::appScene_s* scene) {
  if (type >= kJobTypes) {
    return;
  }
  for (uint32_t& buffer : Record(manager, slot, type).commandBuffer) {
    if (buffer == 0) {
      buffer = render::renderCommandBufferCreate();
    }
  }
}
DETIP_NATIVE(sub_82257A00, rendermanagerEnsureCommandBuffers);

// rendermanagerClearLists(manager): the draw lists emptied and every job's record but its command buffers cleared.
void rendermanagerClearLists(scene::sceneRenderManagerWorkspace_s* manager) {
  for (uint32_t parity = 0; parity < kTickParities; ++parity) {
    rendermanagerGetRenderList(manager, 0, parity)->count = 0;
    for (uint32_t type = 0; type < kJobTypes; ++type) {
      rendermanagerJobRecord_s& record = Record(manager, 0, type);
      record.rendered[parity] = 0;
      record.busy[parity] = 0;
      record.finishedValue[parity] = 0;
      record.resultA[parity] = 0;
      record.resultB[parity] = 0;
    }
  }
}
DETIP_NATIVE(sub_82256250, rendermanagerClearLists);

// rendermanagerRemoveAvatar(manager, avatar): the avatar's units of the draw lists switched off (its jobs finished
// before, rendermanagerSystemPinataPurgeJobsOnAvatarRemoval).
void rendermanagerRemoveAvatar(scene::sceneRenderManagerWorkspace_s* manager, avatar::avatarInst_s* avatar) {
  for (uint32_t parity = 0; parity < kTickParities; ++parity) {
    rendermanagerRenderList_s* const list = rendermanagerGetRenderList(manager, 0, parity);
    for (int32_t i = 0; i < list->count; ++i) {
      if (list->units[i].object == avatar) {
        list->units[i].enabled = 0;
      }
    }
  }
}

// rendermanagerSystemCommonExecuteAndSpawn(scene, type, slot, useTiling, renderedAnything): the job of the tick before
// waited for and its command buffer run into the frame, then this tick's job spawned. 0 while the render thread is
// stopped, when the caller draws for itself.
uint32_t rendermanagerSystemCommonExecuteAndSpawn(app::appScene_s* scene, uint32_t type, uint32_t slot, [[maybe_unused]] uint32_t useTiling, uint32_t* renderedAnything) {
  if (renderedAnything != nullptr) {
    *renderedAnything = 0;
  }
  if (rendermanagerGetSyncFlags()->synced != 0) {
    return 0;
  }
  scene::sceneRenderManagerWorkspace_s* const manager = &scene->renderManager;
  const uint32_t previous = (app::appGetTickCount() & 1) ^ 1;
  rendermanagerSystemCommonWaitForJobToFinish(manager, previous, type, slot);
  if (type < kJobTypes) {
    uint32_t tick = 0;
    const uint32_t buffer = rendermanagerGetFinishedCommandBuffer(manager, previous, slot, &tick, type);
    if (buffer != 0) {
      render::renderCommandBufferRun(buffer);
      if (renderedAnything != nullptr) {
        *renderedAnything = 1;
      }
    }
  }
  rendermanagerSystemCommonRender(manager, type, scene, slot);
  return 1;
}
DETIP_NATIVE(sub_82257708, rendermanagerSystemCommonExecuteAndSpawn);

}  // namespace detip::native::rendermanager
