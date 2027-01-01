#pragma once

// scene, native: the functions of the control area that have native versions, by the source file they mirror (the
// scene's controllers and their object class and net sync, the clock, timers and transitions, the lighting, the look
// at points, the markers and the effects). Each is marked with its guest symbol where it is defined.
//
// The scene controller class installs its function table getter on the class table with
// sceneControlObjClassFuncGetInstall, and its serialiser on the serialise tree's node types with
// sceneControlSerialiseInstall; both have to run once before the first controller is made or loaded (native only, the
// guest's tables are constant data). The screen saver's blend is a native allocation made cleared on first use
// (sceneMainGetScreenSaver).
//
// Not as on the guest: sceneControlSendMsgToAllControllersOfTypeInScene and _sceneControlObjInstDrawScene return
// nothing, where the original leaves whatever r3 last held (a controller, the scene, or the last handler's result) for
// callers that pass it on as their own message result.

#include <cstdint>

#include "game/ds/ds_linkedlist.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::marker {

struct markerList_s;  // a level's markers (game/marker)

}  // namespace detip::native::marker

namespace detip::native::scene {

struct sceneTransition_s;  // a scene transition (the misc area's, scene_misc_types.h)

// scene_control.cpp
void sceneControlSendMsgToAllControllersOfTypeInScene(app::appScene_s* scene, uint32_t defId, obj::objMsg_s* msg);
int32_t sceneControlPurgeDeleteList(sceneControlWorkspace_s* controlWorkspace, app::appScene_s* scene);
void sceneControlInsertControllers(sceneControlWorkspace_s* controlWorkspace, app::appScene_s* scene);
void sceneControlSendBeginMessageToDynamicControllers(sceneControlWorkspace_s* controlWorkspace, app::appScene_s* scene);
void sceneControlClearDynamicControllers(sceneControlWorkspace_s* controlWorkspace);
void sceneControlRemoveInst(sceneControlObjInst_s* control);
sceneControl_s* sceneControlFindControllerFromObjDefId(sceneControlList_s* controlWorkspace, uint32_t objDefId);
sceneControlObjInst_s* sceneControlInsertController(const uint8_t* paramsAid, app::appScene_s* scene, const obj::gameIdComplete_s* completeId, int32_t isLoading);
ds::dsLinkedListNode_s* sceneGetFirstListenerNode(app::appScene_s* scene);  // native only
obj::objInst_s* sceneListenerFromNode(ds::dsLinkedListNode_s* node);        // native only

// scene_control/scene_control_netsync/scene_control_netsync_create.cpp
void _sceneControlNetSyncCreatePack(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _sceneControlNetSyncCreateUnpack(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _sceneControlNetSyncCreateExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
uint32_t _sceneControlNetSyncCreateGetInitialSizeInBits(const obj::objInst_s* obj);
uint32_t _sceneControlNetSyncCreateGetParamsSize(const obj::objNetSyncCreateParams_s* params);

// scene_control/scene_control_netsync/scene_control_netsync_destroy.cpp
void _sceneControlNetSyncDestroyPack(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _sceneControlNetSyncDestroyUnpack(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _sceneControlNetSyncDestroyExecute(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params);
uint32_t _sceneControlNetSyncDestroyGetInitialSizeInBits(const obj::objInst_s* obj);

// scene_control/scene_control_netsync/scene_control_netsync_update.cpp
uint32_t _sceneControlNetSyncUpdateGetParamsSize(const obj::objNetSyncCreateParams_s* params);
void _sceneControlNetSyncUpdatePack(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset);
void _sceneControlNetSyncUpdateUnpack(obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t _sceneControlNetSyncUpdateGetInitialSizeInBits(const obj::objInst_s* obj);

// scene_control/scene_control_obj/scene_control_obj_class.cpp
void j_sceneControlRemoveInst(obj::objInst_s* obj);
obj::objFunc_s* sceneControlObjClassFuncGet();
void sceneControlObjClassFuncInit(sceneControlObjFunc_s* controlFunc);

// The controller class's getter handed to the class table, and its serialiser to the serialise tree's node types
// (native only: the guest's tables have them from the start). Each runs once before the first controller.
void sceneControlObjClassFuncGetInstall();
void sceneControlSerialiseInstall();

// scene_control/scene_control_obj/scene_control_obj_inst.cpp
int32_t _sceneControlObjInstConstruct(sceneControlObjInst_s* objInstance, const sceneControlObjParams_s* objParameters, int32_t isSerialising);
void _sceneControlObjInstDestruct(sceneControlObjInst_s* objInstance);
void _sceneControlObjInstDrawScene(sceneControlObjInst_s* objInstance, uint32_t drawParams);
int32_t sceneControlObjInst_Serialise(serialise::serialiseStream_s* stream, sceneControlObjInst_s* toBeSerialised);
void j__sceneControlObjMessageHandler(sceneControlObjInst_s* objInstance, obj::objMsg_s* msg);
void _sceneControlObjInstTick(sceneControlObjInst_s* objInstance);

// scene_control/scene_control_obj/scene_control_obj_message.cpp
void _sceneControlObjMessageHandler(sceneControlObjInst_s* objInst, obj::objMsg_s* msg);

// scene_timer.cpp
void sceneTimerFree(sceneTimer_s* timer);
int32_t sceneTimerCountDown(sceneTime_s* time, float* timer);
void sceneTransitionFadeToBlackDraw(sceneTransition_s* transition);
void sceneTransitionFadeToBlackStartFadeOut(sceneTransition_s* transition);
void sceneTransitionNoneStartFadeOut(sceneTransition_s* transition);
void sceneTransitionNoneStartFadeIn(sceneTransition_s* transition);
int32_t sceneTimerWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneTimerWorkspace_s* toBeSerialised);

// The clock's time scale and pause timer, which the original reads inline (native only, unmarked).
float sceneTimeGetScale(const sceneTime_s* time);
float sceneTimeGetPause(const sceneTime_s* time);

// scene_light.cpp
void sceneLightInit(sceneLightWorkspace_s* lightWorkspace);
int32_t sceneLightInsertPointLight(sceneLightWorkspace_s* lightWorkspace);
int32_t sceneLightRemovePointLight(const sceneLightWorkspace_s* lightWorkspace, int32_t ref);
void sceneLightSetPointLightPosition(const sceneLightWorkspace_s* lightWorkspace, int32_t ref, const ml::mlVec* pos);
int32_t sceneLightWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneLightWorkspace_s* toBeSerialised);

// scene_lookat.cpp
sceneLookAt_s* sceneLookAtInsertOffset(sceneLookAtWorkspace_s* lookAtWorkspace, avatar::avatarInst_s* avatar, int32_t jointId, const ml::mlVec* localOffset);
sceneLookAt_s* sceneLookAtInsertBlank(sceneLookAtWorkspace_s* lookAtWorkspace);
void sceneLookAtRemove(sceneLookAt_s* lookat, app::appScene_s* scene);
void sceneLookAtChangeOffset(sceneLookAt_s* lookAt, int32_t jointId, const ml::mlVec* localOffset);
sceneLookAt_s* sceneLookAtGetClosestLookAtOnAvatar(avatar::avatarInst_s* avatar, const ml::mlVec* position);
int32_t sceneLookAt_Locator_Serialise(serialise::serialiseStream_s* stream, sceneLookAtLocator_s* toBeSerialised);
int32_t sceneLookAt_Joint_Serialise(serialise::serialiseStream_s* stream, sceneLookAtJoint_s* toBeSerialised);
int32_t sceneLookAt_Offset_Serialise(serialise::serialiseStream_s* stream, sceneLookAtOffset_s* toBeSerialised);
sceneLookAt_s* meInsertLookAt(sceneLookAtWorkspace_s* lookAtWorkspace, avatar::avatarInst_s* avatar, int32_t type);
int32_t sceneLookAt_Serialise(serialise::serialiseStream_s* stream, sceneLookAt_s* toBeSerialised);

// The screen saver's blend (g_screenSaver, 0x82C4E860), made cleared on first use (native only, unmarked).
sceneScreenSaver_s* sceneMainGetScreenSaver();
void sceneMainTickScreenSaver();
void sceneCutsceneBlendIn();
void sceneCutsceneBlendOut();

// scene_marker.cpp
int32_t sceneMarkerGetTotalNumberOfType(sceneMarkerWorkspace_s* markerWorkspace, uint32_t markerId);
uint16_t sceneMarkerGetFirst(sceneMarkerWorkspace_s* markerWorkspace, uint32_t markerId);
uint16_t sceneMarkerGetNthOfType(sceneMarkerWorkspace_s* markerWorkspace, uint32_t markerId, int32_t n);
uint32_t sceneMarkerGetClosestOfType(sceneMarkerWorkspace_s* markers, const ml::mlVec* pos, uint32_t type);
uint16_t sceneMarkerGetNextMarkerOfType(sceneMarkerWorkspace_s* markerWorkspace, uint32_t uniqueId, uint32_t markerId, int32_t wrap);

// The marker set's marker list, which the original reads inline (native only, unmarked).
marker::markerList_s* sceneMarkerWorkspaceGetList(const sceneMarkerWorkspace_s* markers);

// scene_effect.cpp
void sceneEffectsTick(sceneEffectsWorkspace_s* effectsWorkspace);
void sceneEffectsDrawStage(fx::effectNode_s* lists, uint32_t stage);
void sceneEffectsPrepareVisibility(fx::effectNode_s* lists);  // native only: meOpaquePass's loop
void sceneEffectsBroadcastMessage(sceneEffectsWorkspace_s* effectsWorkspace, obj::objMsg_s* msg);
void sceneEffectCreateCameraSplash(app::appScene_s* scene, const char* perturbationAid, const char* highlightAid);

// The links of the scene's lists as the control area inlines them. A node's prevPtr and nextPtr; a list's sentinel has
// its first node as next.

// The node taken out of its list and cleared.
inline void SceneListUnlink(ds::dsLinkedListNode_s* node) {
  ds::dsLinkedListNode_s* const previous = node->prevPtr;
  if (previous != nullptr) {
    previous->nextPtr = node->nextPtr;
  }
  ds::dsLinkedListNode_s* const next = node->nextPtr;
  if (next != nullptr) {
    next->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
}

// The node linked after the last node of the list.
inline void SceneListAppend(ds::dsLinkedListNode_s* sentinel, ds::dsLinkedListNode_s* node) {
  ds::dsLinkedListNode_s* tail = sentinel;
  while (tail->nextPtr != nullptr) {
    tail = tail->nextPtr;
  }
  tail->nextPtr = node;
  node->prevPtr = tail;
  node->nextPtr = nullptr;
}

using ds::AppendForward;

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's fields of the control area other modules read inline (native only, unmarked): its clock (+0xC20), its
// controller lists (+0xEC), its marker set (+0x588) and its effect list heads (the effect workspace's at +0x110).
scene::sceneTime_s* appSceneGetTime(appScene_s* scene);
scene::sceneControlList_s* appSceneGetControllers(const appScene_s* scene);
scene::sceneMarkerWorkspace_s* appSceneGetMarkers(appScene_s* scene);
fx::effectNode_s* appSceneGetEffectLists(appScene_s* scene);

}  // namespace detip::native::app
