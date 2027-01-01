#pragma once

// app, native (stage 2): the scene stack (stage 1 game/app/app_scene.cpp, app_scene/app_scene_pinata.cpp and
// app_ticker.cpp): pushing, popping and ticking the app's five scene units, the active and drawn scene, pausing all
// scenes and the garden kept ticking under a child scene.

#include <cstdint>

#include "game/app/app_scene_types.h"
#include "game/obj/obj_types.h"
#include "game/serialise/serialise_types.h"

namespace detip::native::app {

// The scene stack (the guest's appSceneWorkspace_s at 0x83D26F70): a native allocation made on first use. Native
// only, unmarked: the original reads the global in place.
appSceneWorkspace_s* appSceneGetWorkspace();

// app_scene.cpp
void appSceneInit();
bool appSceneTick();
void appSceneDraw(int32_t pass, uint32_t flags);
int32_t appSceneGetIsTheDrawnScene(appScene_s* scene);
appScene_s* appSceneGetDrawnScene();
int32_t appSceneGetDrawnSceneId();
void appScenePostDraw();
uint32_t appScenePop(appScene_s* scene, uint32_t keepJobs);
int32_t appScenePopSceneId(int32_t id);
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive);
appScene_s* appSceneLoad(const char* label, int32_t id);
appScene_s* appSceneGetActiveScene();
uint32_t appSceneGetActiveSceneId();
uint32_t appSceneGetCount();
void meDemoteCurrentScene();
void mePromoteCurrentScene();
void meNotifyDemotedSceneOfPromotedScene(appScene_s* demoted);
appSceneUnit_s* meLoadSceneInAvailableUnit(int32_t id);
void meLoadSceneIntoUnit(const char* sceneName, int32_t id, appSceneUnit_s* unit);
void meUnloadUnit(appSceneUnit_s* unit);
void appSceneTickSceneChanges();
int32_t appSceneWorkspace_Serialise(serialise::serialiseStream_s* stream, appSceneWorkspace_s* workspace);
int32_t appSceneUnit_Serialise(serialise::serialiseStream_s* stream, appSceneUnit_s* unit);
int32_t appSceneSwitchToThread(int32_t id);
appScene_s* appSceneGetThreadWorkspace(int32_t id);
int32_t appSceneGetThreadId(const appScene_s* scene);
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);
appScene_s* appSceneGetParentScene(const appScene_s* scene);
int32_t appSceneIsScenePackageLoaded(appScene_s* scene);
void appScenePauseAllScenes();
void appSceneUnpauseAllScenes();
void appSceneUnpauseAllScenesAfterGuide();
void appSceneUnpauseAllScenesAfterNoController();
void appSceneSetModeAllScenes(int32_t mode);
int32_t appSceneIsKeepingGardenTicking(appScene_s* scene);
void appSceneKeepGardenTicking(appScene_s* scene);
void appSceneSendMsgToAllSceneControllersInAllScenes(obj::objMsg_s* msg);

// app_ticker.cpp
int32_t appTickerDelayed_Serialise(serialise::serialiseStream_s* stream, appTickerDelayed_s* delayed);

// app_scene/app_scene_pinata.cpp
void meSceneLoadCallback(appScene_s* scene);
void meAppInitCallback(appScene_s* scene);
void meAppTickCallback(appScene_s* scene);

}  // namespace detip::native::app
