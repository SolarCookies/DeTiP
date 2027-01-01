// scene_main_kill, native: leaving a scene: every module told and emptied, the scene's graph, hit tests and post
// process texture released, the per scene state of the light module and the app cleared, then the asset manager purged
// until nothing is left to free.

#include <cstddef>

#include "game/astar/astar_nodestates.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "platform/platform_time.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The debug hooks the kill calls with the scene (the original inlines the calls: the hooks at 0x83D28CF0, +16, +20
// and +24): first, once the hit tests are emptied, and once the sky dome is reset; and the one it calls once the pause
// menu is set up again.
constexpr uint32_t kHookKillFirst = 4;
constexpr uint32_t kHookKillObjects = 5;
constexpr uint32_t kHookKillLast = 6;
constexpr uint32_t kHookSceneKilled = 34;

// The two waits of each purge round (Sleep(1)).
constexpr double kPurgeSleepSeconds = 0.001;

// The scene's three hit test workspaces, each locked (its partition lock slot) while it is emptied.
constexpr int kHitWorkspaces = kSceneObjHitWorkspaces;

// The three hit test workspaces emptied (their ignore lists cleared, their contacts forgotten and their result lists
// freed), each under its partition lock slot.
void EmptyHitLists(app::appScene_s* scene) {
  sceneObjHitWorkspaceMain_s* hits = &scene->objhit;
  for (int i = 0; i < kHitWorkspaces; ++i) {
    sceneObjHitWorkspace_s* workspace = &hits->workspaces[i];
    hits->scene->partition._common.isLocked[i] = 1;
    ds::dsList_s* list = workspace->ignoreList;
    uint8_t* first = list->base;
    list->listSize = 0;
    list->top = first;
    for (sceneObjHitContact_s& contact : workspace->contacts) {
      ds::dsList_s* results = contact.hitResultList;
      contact.avatar = nullptr;
      if (results != nullptr) {
        gl::glMemFree(results);
        contact.hitResultList = nullptr;
      }
    }
    hits->scene->partition._common.isLocked[i] = 0;
  }
}

// The scene's A* graph (through its own free function) and node states freed.
void FreeAStar(app::appScene_s* scene) {
  sceneAStarWorkspace_s* aStar = &scene->aStar;
  if (aStar->data == nullptr) {
    return;
  }
  astar::aStarData_s* data = aStar->data;
  if (data != nullptr) {
    const astar::aStarDataFreeFunc freeFn = data->virtualFns.freeFn;
    if (freeFn != nullptr) {
      freeFn(data);
    }
    gl::glMemFree(data);
    aStar->data = nullptr;
  }
  astar::aStarNodeInst_s* nodes = aStar->nodes;
  if (nodes != nullptr) {
    astar::aStarNodeStatesForget(nodes);  // native only: its record of written states dropped with it
    gl::glMemFree(nodes);
    aStar->nodes = nullptr;
  }
}

// An asset unit the post process settings hold, closed.
void CloseUnitOf(Ptr<void>& field) {
  void* data = field;
  if (data == nullptr) {
    return;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  field = nullptr;
}

// The users of the fog's textures drop by the scene; the last closes their units. (The haze's noise, which the console
// made and let go with them, is kept for the program.)
void ReleasePostProcessTexture() {
  post::postSettings_s* settings = post::postGetSettings();
  if (settings->textureUsers == 0) {
    return;
  }
  --settings->textureUsers;
  if (settings->textureUsers > 0) {
    return;
  }
  CloseUnitOf(settings->unitDataA);
  CloseUnitOf(settings->unitDataB);
}

// The kill message to every controller of the scene's list (through its class's message handler), each reading its
// next link first.
void SendToControllers(app::appScene_s* scene, obj::objMsg_s* msg) {
  for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
    sceneControlObjInst_s* controller = reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(sceneControlObjInst_s, listNode));
    link = link->nextPtr;
    obj::objInst_s* inst = &controller->objInstance;
    inst->func->message(inst, msg);
  }
}

// The per scene counts of the light module's shadow buffers and its point light list, cleared as the scene goes.
void ClearLightState() {
  light::lightMainGetWorkspace()->pointLightList = nullptr;
  light::lightShadowShadowBuffers_s* buffers = light::lightShadowGetShadowBuffers();
  buffers->buffers[0].shadowCount = 0;
  buffers->buffers[0].lowPriorityShadowCount = 0;
  buffers->buffers[1].shadowCount = 0;
  buffers->buffers[1].lowPriorityShadowCount = 0;
}

}  // namespace

// sceneMainKillExitScene(kill, scene): the scene left, with killActive set while it runs. Every controller, the ui and
// every avatar are told (the scene's end); the modules empty their lists and reset; the asset units close; then the
// asset manager is purged and ticked (with two 1 ms sleeps a round) until a purge frees nothing.
void sceneMainKillExitScene(sceneMainKillWorkspace_s* kill, app::appScene_s* scene) {
  kill->killActive = 1;
  rendermanager::rendermanagerSystemPinataPurgeJobsOnSceneDestruct(scene);
  debug::debugHookCall(kHookKillFirst, scene);
  cutscene::cutsceneMainKill(&scene->cutscene);

  modding::avatars::SceneGoes(scene);       // native only
  modding::avatars::ObjectsGoWith(scene);  // native only

  // The end message to the controllers and the ui, then a second to the avatars.
  obj::objMsg_s controllersMsg;
  obj::objMsgInit(&controllersMsg, kMsgSceneEnd);
  SendToControllers(scene, &controllersMsg);
  ui::uiSystemMessageHandler(&controllersMsg);
  obj::objMsg_s avatarsMsg;
  obj::objMsgInit(&avatarsMsg, kMsgSceneEnd);
  sceneObjMsgSendToAllAvatars(scene, &avatarsMsg);

  sceneControlPurgeDeleteList(&scene->control, scene);
  sceneObjPurgeDeleteList(&scene->obj, scene, 1);
  EmptyHitLists(scene);
  debug::debugHookCall(kHookKillObjects, scene);
  FreeAStar(scene);
  scenePartitionSceneKill(&scene->partition);
  ReleasePostProcessTexture();
  *draw::draw25dGetSpriteCount() = 0;
  sceneStreamReset(&scene->stream);
  // Retail tests the sound module's address for null before it releases it.
  sceneSfxRelease(&scene->sfx);
  ds::dsList2Destruct(&scene->region.regionList);
  scene->region.allUnitsFlags = 0;
  sceneSkyDomeReset(&scene->skydome);
  debug::debugHookCall(kHookKillLast, scene);

  ui::uiSystemInst_s* ui = ui::uiSystemGetInst();
  const ui::uiSystemContextFunc killHook = ui->callbacks.onSceneKill;
  if (killHook != nullptr) {
    killHook(ui->hookContext);
  }
  const app::appScene_s* firstScene = app::appSceneWorkspaceGetUnitScene(0);
  *app::appMainGetTicksSceneChange() = 0;
  if (scene == firstScene) {
    pad::mePadHardwareRumbleEnd(0);
  }
  marker::markerList_s* markers = scene->marker.list;
  if (markers != nullptr) {
    gl::glMemFree(markers);
    scene->marker.list = nullptr;
  }
  ds::dsList_s* units = scene->scriptList;
  if (units != nullptr) {
    ds::dsListIterateAll(units, serialise::meCloseAssetUnit, nullptr);
    gl::glMemFree(scene->scriptList.get());
    scene->scriptList = nullptr;
  }

  int32_t* musicPlaying = sceneScript2GetMusicPlaying();
  if (*musicPlaying != 0) {
    *musicPlaying = 0;
  }
  const sceneMainHookFunc killSceneHook = sceneMainGetHooks()->kill;
  if (killSceneHook != nullptr) {
    killSceneHook();
  }
  if (app::appMainGetPauseMode() == app::kAppMainPauseModePaused) {
    app::appMainPauseInit();
    debug::debugHookCall(kHookSceneKilled, nullptr);
  }
  cam::camShakeReset();
  gl::glMemFree(scene->light.pointLights.get());
  scene->light.pointLights = nullptr;
  ClearLightState();
  audio::audioWavebankUnloadAllUnused();

  const platform::Ticks sleep = platform::SecondsToTicks(kPurgeSleepSeconds);
  int32_t freed;
  do {
    freed = asset::assetManPurge();
    asset::assetManTick();
    platform::SleepPrecise(sleep);
    asset::assetManTick();
    platform::SleepPrecise(sleep);
  } while (freed != 0);
  kill->killActive = 0;
}
DETIP_NATIVE(sub_82262110, sceneMainKillExitScene);

}  // namespace detip::native::scene
