#pragma once

// rendermanager, native: the render manager (stage 1 game/rendermanager): the game thread's side (the job records of
// each scene, spawning a job as mail to the render thread, waiting for jobs, purging them when a scene or an avatar
// goes, the screen mask's occlusion queries) and the render thread's (its mail and its ring of jobs). The passes the
// jobs run and the captured render state are the renderer's (rendermanager_pending.h).
//
// The screen mask manager is laid out here with its query items as pointers: scene_pinata_types.h's
// rendermanagerScreenMaskManager_s (scene's own layout of the same block, read only to this module) keeps them as
// guest words, and has to take this definition instead (the report lists it). Until then a file includes one or the
// other, never both.

#include <cstddef>
#include <cstdint>
#include <mutex>

#include "ml/ml_isect.h"
#include "ml/ml_types.h"
#include "game/rendermanager/rendermanager_screenmask_types.h"
#include "render/render_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::player {

struct playerProfileWildcards_s;

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneRenderManagerWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::rendermanager {

// The job types: the dual, cube and regular shadow buffer passes, the main pass's opaque and transparent halves, the
// light volumes with depth of field and fog; the screen mask (6) keeps its busy words in the mask manager.
inline constexpr uint32_t kJobTypes = 6;
inline constexpr uint32_t kJobScreenMask = 6;

// A job type's record in a scene's render manager (12 words, one of each pair per tick parity): the recorded command
// buffer, whether the renderer has run it, whether it is busy, the tick it was spawned on (handed back with the
// command buffer), and the two results rendermanagerOnJobFinished records.
struct rendermanagerJobRecord_s {
  uint32_t commandBuffer[kTickParities];
  uint32_t rendered[kTickParities];
  uint32_t busy[kTickParities];
  uint32_t finishedValue[kTickParities];
  uint32_t resultA[kTickParities];
  uint32_t resultB[kTickParities];
};

// The job records at the start of a scene's render manager (scene::sceneRenderManagerWorkspace_s, whose first 288 bytes
// these are), one set a slot (3143 words apart: slot 0 is the only one the game uses).
struct rendermanagerJobRecords_s {
  rendermanagerJobRecord_s types[kJobTypes];
};

static_assert(sizeof(rendermanagerJobRecord_s) == 48 && sizeof(rendermanagerJobRecords_s) == 288);

// The render state captured for a job (rendermanagerCaptureGlobalState, 14860 bytes; docs/re/frame.md 4.2): the
// camera's matrices and the shadow buffers', the lights, the fog, the camera, the output viewport, the tick and the
// scene's clock, as the job's draws read them a frame later. The offsets are the ones the consumers read (the IDB's
// type drifts at the tail); the draw params' view (sceneObjDrawView_s, +16 of the draw params) is this record.
inline constexpr uint32_t kGlobalStateMatrices = 10;
inline constexpr uint32_t kGlobalStatePointLights = 256;

// The matrices: 0 the view, 1 the projection (both D3DX row vector order), 3 the projection with a field of view 1.2
// times wider, 4 and 5 the single sun shadow's view and projection, 6 and 7 the dual shadow's views, 8 and 9 its
// projections.
inline constexpr uint32_t kGlobalStateView = 0;
inline constexpr uint32_t kGlobalStateProjection = 1;
inline constexpr uint32_t kGlobalStateWideProjection = 3;
inline constexpr uint32_t kGlobalStateShadowView = 4;
inline constexpr uint32_t kGlobalStateShadowProjection = 5;
inline constexpr uint32_t kGlobalStateDualShadowViews = 6;        // inner, outer
inline constexpr uint32_t kGlobalStateDualShadowProjections = 8;  // inner, outer

// The ordered point lights, a table a value (lightMainPointLight_s's).
struct rendermanagerPointLights_s {
  ml::mlVec4 positionAndReach[kGlobalStatePointLights];  // the reach 0.8 times the radius
  ml::mlVec4 colour[kGlobalStatePointLights];
  float intensity[kGlobalStatePointLights];
  float radius[kGlobalStatePointLights];
  int32_t type[kGlobalStatePointLights];
  int32_t enabled[kGlobalStatePointLights];
  int32_t ref[kGlobalStatePointLights];
};

struct rendermanagerGlobalState_s {
  ml::mlMtx44 matrices[kGlobalStateMatrices];   // +0
  ml::mlMtx44 cubeShadowFaces[6];               // +640 the point light cube shadow's face transforms
  ml::mlMtx44 secondaryLightOrientation;        // +1024
  ml::mlVec sunPosition;                        // +1088 -1900 times the sun's direction, or the override's
  ml::mlVec shadowFocusPoint;                   // +1100
  ml::mlVec sunDirection;                       // +1112 lightMainWorkspace_s.dirLightDir
  ml::mlVec4 ambient;                           // +1124
  ml::mlVec4 modelAmbient;                      // +1140
  ml::mlVec4 sunColour;                         // +1156
  rendermanagerPointLights_s pointLights;       // +1172
  int32_t numPointLights;                       // +14484
  ml::mlVec4 darknessTint[2];                   // +14488 the post process' darkness tint and its scalars
  float fogNear;                                // +14520
  float fogFar;                                 // +14524
  float fogOpacity;                             // +14528
  ml::mlVec4 fogColour;                         // +14532
  ml::mlVec cameraPosition;                     // +14548
  ml::mlVec viewDirection;                      // +14560
  ml::mlFrustum_s frustum;                      // +14572 the camera's clip frustum, the draw list's culling
  float nearDist;                               // +14740
  float farDist;                                // +14744
  float aspect;                                 // +14748 of the camera's aspect type: 4:3, 16:9 or 2.35:1
  float fovY;                                   // +14752 degrees
  uint8_t unknown_39A4[4];                      // +14756 its first byte cleared
  float screenRatio;                            // +14760 the camera's
  float screenDist;                             // +14764
  int32_t viewport[4];                          // +14768 the output viewport: x, y, width, height in pixels
  uint32_t commandParity;                       // +14784 the job's command buffer parity
  uint32_t listParity;                          // +14788 the draw list's parity
  uint32_t tick;                                // +14792 the game's tick
  float sceneSecs;                              // +14796 the scene timer's elapsed seconds
  float sceneDelta;                             // +14800 the scene's step this tick, 0 while paused
  int32_t toggleIndex;                          // +14804 appScene_s.toggleIndex
  int32_t poseBuffer;                           // +14808 appScene_s.poseIndex: the pose buffer the models draw with
  uint32_t membranesPaused;                     // +14812 1 unless the scene plays
  int32_t drawMode;                             // +14816 from the scene's render setup callback, 0 without one
  uint32_t floatingPointDepth;                  // +14820
  ml::mlVec4 skyAmbient;                        // +14824 weatherGetSkyAmbient's
  ml::mlVec cursorPosition;                     // +14840 where the garden's shown cursor is, the origin without one
  float dayFraction;                            // +14852 the garden clock's time of day, 0 to 1
  uint32_t screenMaskValid;                     // +14856 the scene's post params' first word; cleared by job 6
};

static_assert(sizeof(rendermanagerGlobalState_s) == 14860);
static_assert(offsetof(rendermanagerGlobalState_s, numPointLights) == 14484 && offsetof(rendermanagerGlobalState_s, cameraPosition) == 14548 && offsetof(rendermanagerGlobalState_s, frustum) == 14572);
static_assert(offsetof(rendermanagerGlobalState_s, viewport) == 14768 && offsetof(rendermanagerGlobalState_s, poseBuffer) == 14808 && offsetof(rendermanagerGlobalState_s, drawMode) == 14816);

// A view's draw list of a tick parity (rendermanagerSystemCommonGenerateRenderList): each unit an object to draw and
// its draw data (the avatar's thread state), at most kRenderListUnits. On the console the lists sat inside the render
// manager's block (+272 + 6148 a parity, the count at +6416); natively they hold pointers, so the manager keeps them
// beside its block, by manager (rendermanagerGetRenderList).
inline constexpr uint32_t kRenderListUnits = 512;

struct rendermanagerRenderUnit_s {
  uint32_t enabled;
  Ptr<avatar::avatarInst_s> object;
  Ptr<const void> data;  // avatar::avatarThreadState_s, the draw params' light
};

struct rendermanagerRenderList_s {
  rendermanagerRenderUnit_s units[kRenderListUnits];
  int32_t count;
};

rendermanagerRenderList_s* rendermanagerGetRenderList(const scene::sceneRenderManagerWorkspace_s* manager, uint32_t view, uint32_t parity);

// A finished job's mail to the game thread (13): which job of which manager, and the two results its command buffer
// gave back (rendermanagerOnJobFinished); the screen mask job's (6) also whether it wants a fence after its buffer, and
// its mask manager, whose records it keeps.
inline constexpr uint32_t kMsgJobFinished = 13;
struct rendermanagerJobFinishedMsg_s {
  uint32_t parity;
  uint32_t type;
  uint32_t slot;
  uint32_t resultA;
  uint32_t resultB;
  uint32_t fence;
  Ptr<scene::sceneRenderManagerWorkspace_s> manager;
  Ptr<rendermanagerScreenMaskManager_s> maskManager;
};

// The recording devices of a render thread (g_jobDevice0 to 5 at 0x82C4E788, 24 bytes a thread, and the screen mask's
// at 0x83A61720): one a job type, made by rendermanagerThreadPinataMultithreadInit. Natively a game device record each,
// recording into the job's command buffer (game/render/render_command_buffer.h).
gpu::D3DDevice* rendermanagerGetJobDevice(uint32_t thread, uint32_t job);

// The screen mask manager of a pinata scene: rendermanager_screenmask_types.h.

// g_rendermanagerSyncFlags (0x82BEFE2C): whether its lock is made (+0), whether the render thread was started (+4), set
// by the game thread's postbox when the render thread synced (+8; the draw code reads it as the camera cut), set until
// the render thread has handled the scene's mail (+12), and the lock (+16, a critical section on the guest). As
// scene_pinata_pending.h lays it out.
struct rendermanagerSyncFlags_s {
  int32_t sectionMade;
  int32_t started;
  int32_t synced;
  int32_t busy;
  std::recursive_mutex section;
};
rendermanagerSyncFlags_s* rendermanagerGetSyncFlags();

// The render threads' flags (12 bytes a thread from 0x82C4E818): stop the worker, holding while an avatar goes.
struct rendermanagerThreadFlags_s {
  int32_t stop;
  int32_t holding;
  uint32_t unknown_08;
};
rendermanagerThreadFlags_s* rendermanagerGetThreadFlags(uint32_t thread);

// A render job message's payload (mail 12, 14900 bytes on the guest with its header): the tick parity (twice), the
// job type, the slot, flags, the captured render state, and the scene.
struct rendermanagerJobMsg_s {
  uint32_t parity;
  uint32_t parityCopy;
  uint32_t type;
  uint32_t slot;
  uint32_t flags;
  rendermanagerGlobalState_s state;
  Ptr<app::appScene_s> scene;
};

// A job of a render thread's ring (14892 bytes on the guest): in use, its kind (the job type), three arguments, the
// pass data, then the scene's render manager, the mask manager and the scene.
struct renderJob_s {
  uint32_t inUse;
  uint32_t kind;
  uint32_t argA;
  uint32_t argB;
  uint32_t argC;
  rendermanagerGlobalState_s data;
  Ptr<scene::sceneRenderManagerWorkspace_s> manager;
  Ptr<rendermanagerScreenMaskManager_s> maskManager;
  Ptr<app::appScene_s> scene;
};

// A render thread's ring of 32 jobs and its state (476568 bytes a bounded thread from 0x83A61720 on the guest).
inline constexpr uint32_t kRenderJobRingSize = 32;
struct renderJobRing_s {
  uint32_t unknown_00;
  renderJob_s jobs[kRenderJobRingSize];
  uint32_t write;    // the next job to fill
  uint32_t read;     // the next job to run
  uint32_t idle;     // set while the ring is drained (names proposed)
  uint32_t flushed;  // set once the mask's queries were flushed on an idle ring
  uint32_t frame;    // the frame a restart mail carried
};
renderJobRing_s* renderJobRingGet(uint32_t thread);  // native only: the running thread's ring

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(renderJob_s) == 14892 && sizeof(renderJobRing_s) == 476568 && sizeof(rendermanagerJobMsg_s) == 14884);
#endif

// rendermanager_system/rendermanager_system_common.cpp
void rendermanagerGlobalStateGetShadowbufferDualUVTransformMtx(const rendermanagerGlobalState_s* state, uint32_t index, ml::mlMtx44* out);
void rendermanagerSystemCommonRender(scene::sceneRenderManagerWorkspace_s* manager, uint32_t type, app::appScene_s* scene, uint32_t slot);
void rendermanagerSystemCommonWaitForJobToFinish(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t type, uint32_t slot);
void rendermanagerGetDarknessTint(const scene::sceneRenderManagerWorkspace_s* manager, ml::mlVec4* tint, ml::mlVec4* scalars);
uint32_t rendermanagerGetFinishedCommandBuffer(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t slot, uint32_t* value, uint32_t type);
uint32_t rendermanagerGetCommandBuffer(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t slot, uint32_t type);
void rendermanagerSystemCommonSetCommandBufferHasBeenRendered(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t slot, uint32_t type);
void rendermanagerOnJobFinished(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t type, uint32_t slot, uint32_t a, uint32_t b);

// rendermanager_system/rendermanager_system_pinata.cpp
int32_t playerProfileWildcard_Serialise(serialise::serialiseStream_s* stream, player::playerProfileWildcards_s* wildcards);
void rendermanagerSystemPinataWaitForAllJobsToFinish(rendermanagerScreenMaskManager_s* manager, scene::sceneRenderManagerWorkspace_s* jobs, uint32_t flags);
void rendermanagerSystemPinataFlushPendingVisQueries(rendermanagerScreenMaskManager_s* manager);
void screenMaskReadOcclusionQueries(rendermanagerScreenMaskManager_s* manager, uint32_t list);
void rendermanagerSystemPinataWaitForJobToFinish(scene::sceneRenderManagerWorkspace_s* manager, uint32_t unused, uint32_t job);
void rendermanagerSystemPinataPurgeJobsOnSceneDestruct(app::appScene_s* scene);
// Native only: the render thread stopped as the program quits (its job in hand finished, its ring emptied, later jobs
// dropped), so nothing it draws outlives the main loop. The console never quits.
void rendermanagerSystemPinataStopRenderThread();
void rendermanagerSystemPinataPurgeJobsOnAvatarRemoval(app::appScene_s* scene, avatar::avatarInst_s* avatar);
int32_t rendermanagerSystemPinataBeginDSVisQuery(rendermanagerScreenMaskManager_s* manager, uint32_t unused, model::modelInst_s* item, gpu::D3DDevice* device);
uint32_t rendermanagerSystemPinataExecuteAndSpawn(app::appScene_s* scene);
void rendermanagerSystemPinataRender(rendermanagerScreenMaskManager_s* maskManager, scene::sceneRenderManagerWorkspace_s* manager, uint32_t type, app::appScene_s* scene, uint32_t slot);
void rendermanagerSystemPinataEndDSVisQueryAndAddToList(rendermanagerScreenMaskManager_s* manager, uint32_t unused, model::modelInst_s* item);

// rendermanager_system/rendermanager_capture.cpp: the main pass's draw list and the state a job draws with (both the
// renderer's on the console, docs/native_renderer.md 4.1). rendermanagerSystemCommonGenerateRenderList is declared in
// game/app/app_main_ida.h as appMainDraw calls it. withDrawMode is set for the main pass's jobs (3 and 4), which take
// the draw mode from the scene's render setup callback.
void rendermanagerClearLists(scene::sceneRenderManagerWorkspace_s* manager);
void rendermanagerRemoveAvatar(scene::sceneRenderManagerWorkspace_s* manager, avatar::avatarInst_s* avatar);
uint32_t rendermanagerSystemCommonExecuteAndSpawn(app::appScene_s* scene, uint32_t type, uint32_t slot, uint32_t useTiling, uint32_t* renderedAnything);
void rendermanagerEnsureCommandBuffers(scene::sceneRenderManagerWorkspace_s* manager, uint32_t slot, uint32_t type, app::appScene_s* scene);
void rendermanagerCaptureGlobalState(rendermanagerGlobalState_s* state, uint32_t parity, uint32_t parity2, app::appScene_s* scene, uint32_t withDrawMode);

// rendermanager_thread/rendermanager_thread_common.cpp: the jobs' passes that are native.
void renderJob6ScreenMask(rendermanagerScreenMaskManager_s* maskManager, scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t parityCopy, app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot);
void rendermanagerThreadCommonRenderMainPassTransparent(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t listParity, app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot);
void rendermanagerThreadCommonRenderMainPassOpaque(scene::sceneRenderManagerWorkspace_s* manager, uint32_t parity, uint32_t listParity, app::appScene_s* scene, rendermanagerGlobalState_s* state, uint32_t slot);

// rendermanager_thread/rendermanager_thread_pinata.cpp
renderJob_s* renderJobRingPop();
void rendermanagerThreadPinataMultithreadInit(void* data);
void renderWorkerThreadLoop();
void rendermanagerThreadPinataCheckPostbox();
void renderJobRingPush(uint32_t kind, uint32_t argA, uint32_t argB, const rendermanagerGlobalState_s* data, app::appScene_s* scene, uint32_t argC);

}  // namespace detip::native::rendermanager
