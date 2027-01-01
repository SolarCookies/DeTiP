#pragma once

// scene, native: the control area's structures (scene_control.cpp and scene_control/, scene_timer.cpp,
// scene_light.cpp, scene_lookat.cpp, scene_marker.cpp, scene_effect.cpp): the scene's controllers and their object
// class, its effects, its clock and timers, its transitions, its lighting, its look at points, its markers and the
// screen saver's blend. Names follow the beta PDB; where it has none they are proposed from the offsets stage 1 reads.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/fx/fx_types.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::db {

struct dbLocatorUnit_s;  // a locator of a model

}  // namespace detip::native::db

namespace detip::native::scene {

// ---------------------------------------------------------------------------------------------------------------------
// Controllers
// ---------------------------------------------------------------------------------------------------------------------

// sceneControlWorkspace_s: the scene's controller lists (sceneMainWorkspace_s +0xEC, 32 bytes). Each sentinel's next is
// the list's first node: the controllers (through their listNode), the ones made since the last insert (listNode as
// well), the dynamic ones (dynamicListNode) and the ones to delete (deleteListNode).
struct sceneControlWorkspace_s {
  ds::dsLinkedListNode_s sentinel;
  ds::dsLinkedListNode_s insertListSentinel;
  ds::dsLinkedListNode_s dynamicListSentinel;
  ds::dsLinkedListNode_s deleteListSentinel;
};

// The names other native modules gave the controller lists (generator_pending.h).
using sceneControlList_s = sceneControlWorkspace_s;

// sceneControlObjInst_s: a scene controller (_sceneControlObjInstConstruct 8225DE40; 160 bytes, the size its class's
// getSize gives). Every scene controller class (the entity scene controls, the cursors) derives from it.
struct sceneControlObjInst_s {
  obj::objInst_s objInstance;
  uint32_t netsync;                         // from its parameters
  Ptr<app::appScene_s> scene;               // set when it is inserted, cleared when the ui is told it is removed
  ds::dsLinkedListNode_s listNode;          // in the scene's controllers, or the ones to insert
  ds::dsLinkedListNode_s dynamicListNode;   // in the scene's dynamic controllers
  ds::dsLinkedListNode_s remoteListNode;
  ds::dsLinkedListNode_s deleteListNode;    // in the scene's controllers to delete
  float clock;                              // runs at the scene's time scale
  uint32_t disablePause;                    // holds one count of the app's pause disables
  uint32_t disableNoControllerTest;         // holds one count of the no controller test's disables
  uint32_t disableScreenSaver;
};

// The name other native modules gave a controller (generator_pending.h).
using sceneControl_s = sceneControlObjInst_s;

// sceneControlObjParams_s: what a controller is built from (208 bytes, the size its class's getSize gives).
struct sceneControlObjParams_s {
  obj::objParams_s __objParameters;
  uint32_t netsync;
  uint32_t disablePause;
  uint32_t disableNoControllerTest;
  uint8_t unknown_C4[4];
  uint32_t disableScreenSaver;              // also what sceneControlInsertController tests while a save loads
  uint8_t unknown_CC[4];
};

// The functions a controller class adds to the obj class's table: its tick, the tick after the scene's objects, its
// draw, the scene pass draw that calls it, and three slots the controller leaves empty.
using sceneControlObjTickFunc = void (*)(sceneControlObjInst_s* inst);
using sceneControlObjDrawFunc = void (*)(sceneControlObjInst_s* inst, uint32_t drawParams);

// sceneControlObjFunc_s: a controller class's function table (sceneControlObjClassFuncInit 8225DCE0; 192 bytes).
struct sceneControlObjFunc_s {
  obj::objFunc_s __objFunc;
  Fn<sceneControlObjTickFunc> tick;
  Fn<sceneControlObjTickFunc> postSceneObjTick;
  Fn<sceneControlObjDrawFunc> draw;
  Fn<sceneControlObjDrawFunc> drawScene;
  Fn<sceneControlObjTickFunc> unknown_B4;
  Fn<sceneControlObjTickFunc> unknown_B8;
  Fn<sceneControlObjTickFunc> unknown_BC;
};

// sceneControlNetSyncCreateParams_s: what the create message unpacks into (48 bytes, its getParamsSize): the generic
// parameters, the controller's parameters asset and the app scene id of its scene.
struct sceneControlNetSyncCreateParams_s {
  obj::objNetSyncCreateParams_s generic;
  uint8_t unknown_1C[4];
  uint8_t objParamsAid[obj::kAidSize];      // assetId_s
  int32_t sceneId;                          // appSceneId_e, 29 for none
  uint8_t unknown_2C[4];
};

// The scene messages the control area sends and answers (objMsg_e, retail numbering; obj_msg_table.cpp has their
// names and sizes).
inline constexpr uint32_t kMsgGeneralGetScene = 6;
inline constexpr uint32_t kMsgSceneBegin = 163;
inline constexpr uint32_t kMsgSceneControllerRemoved = 164;
inline constexpr uint32_t kMsgSceneEnd = 167;
inline constexpr uint32_t kMsgSceneLookAtRemoved = 172;
inline constexpr uint32_t kMsgSceneStackDemotion = 181;
inline constexpr uint32_t kMsgSceneStackPromotion = 182;
inline constexpr uint32_t kMsgSceneTargetRemoved = 184;
inline constexpr uint32_t kMsgSceneControlSceneInsert = 187;

// A message carrying a scene (objMsgId_General_GetScene, answered; objMsgId_SceneControl_SceneInsert).
struct sceneMsgScene_s {
  obj::objMsg_s header;
  Ptr<app::appScene_s> scene;
};

// A message carrying a controller (objMsgId_Scene_ControllerRemoved, objMsgId_Scene_StackPromotion).
struct sceneMsgController_s {
  obj::objMsg_s header;
  Ptr<sceneControlObjInst_s> controller;
};

// ---------------------------------------------------------------------------------------------------------------------
// Effects
// ---------------------------------------------------------------------------------------------------------------------

// The scene's effect lists, one per effectBase.list.
inline constexpr uint32_t kSceneEffectLists = 27;

// sceneEffectsWorkspace_s: the scene's running effects (sceneMainWorkspace_s +0x10C, 8 bytes): the scene, and its
// kSceneEffectLists effect list heads.
struct sceneEffectsWorkspace_s {
  Ptr<app::appScene_s> scene;
  Ptr<fx::effectNode_s> lists;
};

// ---------------------------------------------------------------------------------------------------------------------
// The clock and timers (the transitions' sceneTransition_s is the misc area's, scene_misc_types.h)
// ---------------------------------------------------------------------------------------------------------------------

// sceneTimerWorkspace_s: the scene's clock (sceneMainWorkspace_s +0xC20, 40 bytes).
struct sceneTimerGameStats_s {
  float timer;
  uint32_t tickedOn;
};
struct glTickerTimeStep_s {
  int32_t count;
  float remainder;
};
struct sceneTimerWorkspace_s {
  Ptr<app::appScene_s> scene;
  float scale;
  float elapsedTotalSecs;
  float elapsedSecs;
  sceneTimerGameStats_s gameStats;
  uint32_t elapsedTicks;
  float pauseTimer;  // above 0 while the scene's time stands still
  glTickerTimeStep_s timeStep;
};

// The name other native modules gave the scene's clock (fx_pending.h, generator2_pending.h, diggablesurface_pending.h).
using sceneTime_s = sceneTimerWorkspace_s;

// sceneTimer_s (name proposed; the beta's message calls it a target): a timer an avatar holds, made by
// sceneTimerCreate (stage 1 scene_stream.cpp) and freed by sceneTimerFree (116 bytes).
inline constexpr uint32_t kSceneTimerDataSize = 32;
struct sceneTimer_s {
  ds::dsLinkedListNode_s avatarListNode;  // in the avatar's _target list
  ds::dsLinkedListNode_s sceneListNode;   // in the scene's sceneTargetWorkspace_s list (+0xBF8)
  Ptr<avatar::avatarInst_s> avatar;
  int32_t unknown_14;                     // 3 when made
  uint8_t unknown_18[4];
  uint32_t unknown_1C;
  uint32_t unknown_20;
  uint8_t unknown_24[4];
  uint8_t data[kSceneTimerDataSize];      // the data it was made with
  uint8_t startData[kSceneTimerDataSize]; // a second copy of it
  float times[3];
};

// The bit of an avatar's partition list mask (scenePartitionInst_s.listMask) set while the avatar holds a timer.
inline constexpr uint32_t kAvatarListHasTimer = 0x20;

// objMsgId_Scene_TargetRemoved: a timer going.
struct sceneMsgTimer_s {
  obj::objMsg_s header;
  Ptr<sceneTimer_s> timer;
  uint32_t unknown_08;
};

// ---------------------------------------------------------------------------------------------------------------------
// Lighting
// ---------------------------------------------------------------------------------------------------------------------

// A colour of the scene's lighting, saved as a sub structure holding it.
struct sceneLightColour_s {
  ml::mlVec4 colour;
};

// The sun: its colour and direction.
struct sceneLightDirectional_s {
  ml::mlVec4 colour;
  ml::mlVec dir;
};

// The scene's fog.
struct sceneLightFog_s {
  float nearDist;
  float farDist;
  float opacity;
  ml::mlVec4 colour;
};

// sceneLightWorkspace_s: the scene's lighting (sceneMainWorkspace_s +0x1E8, 108 bytes as its serialiser gives it).
// Point lights are the light module's lights.
struct sceneLightWorkspace_s {
  sceneLightColour_s ambient;
  sceneLightColour_s modelAmbient;
  sceneLightDirectional_s directional;
  float blueShiftScalar;
  uint32_t valid;                          // set by sceneLightInit
  sceneLightFog_s fog;
  uint32_t enableCubeFog;
  Ptr<ds::dsList_s> pointLights;           // of light::lightMainPointLight_s
  int32_t curRef;                          // the reference the next point light gets
};

// sceneDepthOfFieldWorkspace_s (name proposed: the beta keeps the scene's depth of field after its lighting): four
// floats the scene script's setup opcode sets (sceneMainWorkspace_s +0x254, the 16 bytes up to the kill workspace).
struct sceneDepthOfFieldWorkspace_s {
  float params[4];
};

// ---------------------------------------------------------------------------------------------------------------------
// Look at points
// ---------------------------------------------------------------------------------------------------------------------

// sceneLookAtWorkspace_s: the scene's look at points (sceneMainWorkspace_s +0x1B4, 52 bytes).
struct sceneLookAtWorkspace_s {
  Ptr<app::appScene_s> scene;
  ds::dsPageList_s lookAtList;  // of sceneLookAt_s
};

// sceneLookAt_Type_e.
inline constexpr int32_t kSceneLookAtFree = 0;
inline constexpr int32_t kSceneLookAtLocator = 1;
inline constexpr int32_t kSceneLookAtJoint = 2;
inline constexpr int32_t kSceneLookAtOffset = 3;
inline constexpr int32_t kSceneLookAtRemoved = 4;

// What a look at is on, by its type: a model locator, a joint, or an offset (in a joint's space, or the avatar's when
// the joint is -1).
struct sceneLookAtLocator_s {
  Ptr<const db::dbLocatorUnit_s> locator;
};
struct sceneLookAtJoint_s {
  int32_t id;
};
struct sceneLookAtOffset_s {
  int32_t jointId;  // its low 16 bits, -1 for none
  ml::mlVec localOffset;
};
union sceneLookAtUnit_u {
  sceneLookAtLocator_s locator;
  sceneLookAtJoint_s joint;
  sceneLookAtOffset_s offset;
};

// sceneLookAt_s: a point avatars look at, a block of the workspace's page list (48 bytes as its serialiser gives it).
// Its type is the page list's in use word, and its node the free queue's node once it is freed.
struct sceneLookAt_s {
  int32_t type;                         // sceneLookAt_Type_e
  ds::dsLinkedListNode_s node;          // in the avatar's look ats (avatarLookAt_s)
  Ptr<avatar::avatarInst_s> avatar;
  sceneLookAtUnit_u unit;
  ml::mlVec position;                   // where it is now
  float radius;
};

static_assert(offsetof(sceneLookAt_s, node) == ds::kPageListFreeNodeOffset);

// objMsgId_Scene_LookAtRemoved: a look at going.
struct sceneMsgLookAt_s {
  obj::objMsg_s header;
  Ptr<sceneLookAt_s> lookAt;
};

// sceneScreenSaver_s (name proposed; g_screenSaver at 0x82C4E860 in IDA): the blend the screen saver runs while a
// cutscene plays. The fields stage 1 reads.
struct sceneScreenSaver_s {
  int32_t state;          // kSceneScreenSaver*
  int32_t activity[4];    // per pad, set by sceneMainScreenSaverReadPads
  float start;            // when the wait began
  float end;              // when it runs out
  float wait;
  float length;           // the cutscene's
  float clock;
};

// sceneScreenSaver_s.state.
inline constexpr int32_t kSceneScreenSaverIdle = 0;
inline constexpr int32_t kSceneScreenSaverWaiting = 1;
inline constexpr int32_t kSceneScreenSaverRunning = 2;
inline constexpr int32_t kSceneScreenSaverTimedOut = 3;

// ---------------------------------------------------------------------------------------------------------------------
// Markers
// ---------------------------------------------------------------------------------------------------------------------

// sceneMarkerWorkspace_s: the scene's markers (sceneMainWorkspace_s +0x588, 8 bytes in retail), its marker list first.
struct sceneMarkerWorkspace_s {
  Ptr<marker::markerList_s> list;
  Ptr<app::appScene_s> scene;  // set by sceneCreate (the beta's second field)
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneControlWorkspace_s) == 32 && sizeof(sceneEffectsWorkspace_s) == 8 && sizeof(sceneTimerWorkspace_s) == 40);
static_assert(sizeof(sceneControlObjInst_s) == 0xA0 && offsetof(sceneControlObjInst_s, netsync) == 0x68 && offsetof(sceneControlObjInst_s, listNode) == 0x70 && offsetof(sceneControlObjInst_s, deleteListNode) == 0x88);
static_assert(offsetof(sceneControlObjInst_s, clock) == 0x90 && offsetof(sceneControlObjInst_s, disableScreenSaver) == 0x9C);
static_assert(sizeof(sceneControlObjParams_s) == 0xD0 && offsetof(sceneControlObjParams_s, netsync) == 0xB8 && offsetof(sceneControlObjParams_s, disableScreenSaver) == 0xC8);
static_assert(sizeof(sceneControlObjFunc_s) == 0xC0 && offsetof(sceneControlObjFunc_s, tick) == 0xA4 && offsetof(sceneControlObjFunc_s, drawScene) == 0xB0);
static_assert(sizeof(sceneControlNetSyncCreateParams_s) == 48 && offsetof(sceneControlNetSyncCreateParams_s, objParamsAid) == 0x20 && offsetof(sceneControlNetSyncCreateParams_s, sceneId) == 0x28);
static_assert(sizeof(sceneTimer_s) == 116 && offsetof(sceneTimer_s, avatar) == 0x10 && offsetof(sceneTimer_s, data) == 0x28 && offsetof(sceneTimer_s, times) == 0x68);
static_assert(sizeof(sceneLightWorkspace_s) == 108 && offsetof(sceneLightWorkspace_s, blueShiftScalar) == 60 && offsetof(sceneLightWorkspace_s, fog) == 68);
static_assert(offsetof(sceneLightWorkspace_s, enableCubeFog) == 96 && offsetof(sceneLightWorkspace_s, pointLights) == 100 && offsetof(sceneLightWorkspace_s, curRef) == 104);
static_assert(sizeof(sceneLightWorkspace_s) + sizeof(sceneDepthOfFieldWorkspace_s) == 0x7C);
static_assert(sizeof(sceneLookAtWorkspace_s) == 52 && sizeof(sceneLookAt_s) == 48 && offsetof(sceneLookAt_s, unit) == 0x10 && offsetof(sceneLookAt_s, position) == 0x20);
static_assert(sizeof(sceneMarkerWorkspace_s) == 8 && sizeof(sceneScreenSaver_s) == 40);
#endif

}  // namespace detip::native::scene
