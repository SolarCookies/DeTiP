#pragma once

// cutscene, native: the cutscene player (stage 1 game/cutscene): a scene's stack of playing cutscenes, each one's
// objects, camera, events and pauses, and their serialisers. Each function is marked with its guest symbol where it
// is defined.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/cutscene/cutscene_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::cutscene {

// The bookkeeping the cutscenes keep for the app (0x83D28CE4 and 0x83D28CE8 on the guest): the cutscenes of the game's
// own that are allocated, and the flags of the last one made (bit 0x80 in a multiplayer session). Native only.
uint32_t* cutsceneGetAllocatedCount();
uint32_t* cutsceneGetFlags();

// The op code run time the effect events share (0x83EA04C0) and where their emitters go (0x82C3AEE8). Native only.
struct cutsceneEmitterPlace_s {
  uint32_t kind;                     // +0x00 0 a volume mask, 1 a locator id, 2 a joint id
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
  uint32_t where;                    // +0x08 the mask or joint id; a locator id is its first short
};

// cutscene_access.cpp: the fields other modules read and write inline (native only).
int32_t cutsceneInstGetActorCount(const cutsceneStackNode_s* cutInst);
avatar::avatarInst_s* cutsceneInstGetActor(const cutsceneStackNode_s* cutInst, int32_t index);
float cutsceneInstGetTime(const cutsceneStackNode_s* cutInst);
float cutsceneInstGetLength(const cutsceneStackNode_s* cutInst);
void cutsceneInstSetUseLastTime(cutsceneStackNode_s* cutInst, uint32_t use);
app::appScene_s* cutsceneWorkspaceGetScene(const cutsceneMainWorkspace_s* ws);
const char* cutsceneGetBaseParamAid();

// cutscene_events.cpp
using cutsceneEventFunc = void (*)(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
cutsceneEventFunc cutsceneEventsGetHandler(uint32_t eventId);           // native only: the event table's handler
cutsceneEvent_Common_Structure_s* cutsceneEventsNext(cutsceneEvent_Common_Structure_s* event);  // native only: the next record (cutsceneEvent_s)
int32_t meTrue(const cutsceneEvent_Common_Structure_s* event, float currentTime, float lastTime, int32_t* startEndFlag, int32_t flush, int32_t catchup);
avatar::dbOpCodeRunTime_s* cutsceneEventsGetOpCodeRuntime(avatar::avatarInst_s* avatar, cutsceneEmitterPlace_s* runTimeUserData);
void meEventsExec(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* eventList, avatar::avatarInst_s* avatar, float currentTime, float lastTime, int32_t flush, int32_t catchup);
void cutsceneEventsFlush(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Common_Structure_s* eventList, avatar::avatarInst_s* avatar, float currentTime, float lastTime);

// cutscene_events/cutscene_events_cutscene.cpp
void meVecAdd(ml::mlVec* out, const ml::mlVec* a, const ml::mlVec* b);
void meVecSub(ml::mlVec* out, const ml::mlVec* a, const ml::mlVec* b);
void cutsceneEventsCutscene_ActivateObject(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_ActivateObject_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_OverlayCamera(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_OverlayCamera_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_SetGrayscaleRemapping(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetGrayscaleRemapping_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_SetSwitch(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetSwitch_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_SetBackgroundSwitch(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetBackgroundSwitch_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_Explode(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_Explode_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_SetDepthOfField(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetDepthOfField_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsCutscene_SetDesaturation(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetDesaturation_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);

// cutscene_events/cutscene_events_fx.cpp
void cutsceneEventsFx_InsertRumble(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertRumble_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFx_InsertCameraShake(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertCameraShake_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFx_InsertCameraShakeEnvelope(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertCameraShakeEnvelope_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFx_InsertMotionBlur(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_InsertMotionBlur_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFx_LightDirectional(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LightDirectional_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFx_LightAmbient(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LightColour_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFx_LightModelAmbient(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LightColour_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEvents_SetColourDisplacement(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SetColourDisplacement_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);

// cutscene_events/cutscene_events_fxnextgen.cpp
void cutsceneEventsFxNextGen_CreateEmitterLocatorId(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_CreateEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFxNextGen_CreateEmitterVolumeMask(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_CreateEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFxNextGen_CreateEmitterJointId(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_CreateEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsFxNextGen_CreateSceneEmitter(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SceneEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);

// cutscene_events/cutscene_events_loopsfx.cpp
void cutsceneEventsLoopSfxExec(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LoopSfx_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);

// cutscene_events/cutscene_events_playsfx.cpp
void cutsceneEventsPlaySfx(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfx_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsPlaySfxMultiChannel(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfxMultiChannel_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsPlaySfx3D(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfx3D_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsStreamOneShotSet(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_StreamOneShot_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsStreamOneShotClear(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_StreamOneShot_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);
void cutsceneEventsPlaySfxFootDown(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfxFootDown_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag);

// cutscene_inst.cpp
cutsceneStackNode_s* meAllocInst(cutsceneMainWorkspace_s* ws, int32_t numObjects, db::dbCutscene_s* cutscene, float duration, float scale, uint32_t flags);
cutsceneStackNode_s* cutsceneInstCreate(cutsceneMainWorkspace_s* ws, const uint8_t* aid, uint32_t flags, float scale, cam::camVirt_s* virt, avatar::avatarInst_s* avatar, int32_t useCamera);
void cutsceneInstFree(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* cutsceneWS);
void cutsceneInstAdjustVirtualCam(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt);
uint32_t cutsceneInstTick(cutsceneStackNode_s* cutInst, cam::camVirt_s* virt, float delta);
void cutsceneInstDraw(cutsceneStackNode_s* cutInst, int32_t cam);
void meInitObjectFromData(cutsceneStackNode_s* cutInst, db::dbCutscene_s* cutscene, avatar::avatarInst_s* avatar, int32_t index, float scale, uint32_t privateAvatars, int32_t keepPos, avatar::avatarInst_s* attachTo, const ml::mlVec* jointOffset);
void meSetupObjectsForCutscene(cutsceneStackNode_s* cutInst, db::dbCutscene_s* cutscene, int32_t disableShadows, float scale, uint32_t privateAvatars, avatar::avatarInst_s* avatar, int32_t insertAvatars);
avatar::avatarInst_s* meCreateCutsceneObject(cutsceneStackNode_s* cutInst, db::dbCutscene_s* cutscene, int32_t charIndex, int32_t disableShadows, float scale);
avatar::avatarInst_s* meCreateObjectFromParams(cutsceneStackNode_s* cutInst, const char* baseParamAid, const ml::mlVec* pos, float modelScale, float scale, const uint8_t* modelAid, int32_t shadowEnabled);
void meOpenNamedEventForCutscene(cutsceneStackNode_s* cutInst, const uint8_t* aid, uint32_t flag);
void meGetCameraPosRotAtTime(cutsceneStackNode_s* cutInst, ml::mlVec* pos, ml::mlQuat* quat, float time);
void meTickAvatars(cutsceneStackNode_s* cutInst, float tweenDelta, float cycle, int32_t addMoveData);
void cutsceneInstSetWp(cutsceneStackNode_s* cutInst, const ml::mlVec* wp);
void cutsceneInstSetPYR(cutsceneStackNode_s* cutInst, const ml::mlRot_s* pyr);
void cutsceneInstSetCycle(cutsceneStackNode_s* cutInst, float cycle, float tweenTime, int32_t catchUp);
void cutsceneInstPause(cutsceneStackNode_s* cutInst, int32_t pause);
int8_t cutsceneInstGetIndex(const cutsceneStackNode_s* cutInst, uint32_t tag);
avatar::avatarInst_s* cutsceneInstGetAvatarFromTag(cutsceneStackNode_s* cutInst, uint32_t tag);
void cutsceneInstRemoveObject(cutsceneStackNode_s* cutInst, int32_t index);
void cutsceneInstPostSerialise(cutsceneStackNode_s* cutInst);

// cutscene_main.cpp and cutscene_main_ida.cpp
void meCutsceneMainReset(cutsceneMainWorkspace_s* ws);
void sceneCutscenePush(cutsceneMainWorkspace_s* ws, const char* tag, int32_t option);
void sceneCutsceneTick(cutsceneMainWorkspace_s* ws);
void cutsceneMainKill(cutsceneMainWorkspace_s* ws);
int32_t cutsceneMainIsActive(const cutsceneMainWorkspace_s* ws);
void meFreeCutscene(cutsceneStackNode_s* cutInst, cutsceneMainWorkspace_s* ws);
int32_t cutsceneObj_Serialise(serialise::serialiseStream_s* stream, cutsceneObj_s* obj);
int32_t cutsceneStackNode_Serialise(serialise::serialiseStream_s* stream, cutsceneStackNode_s* node);

}  // namespace detip::native::cutscene
