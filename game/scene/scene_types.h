#pragma once

// scene, native: the scene (sceneMainWorkspace_s in the beta PDB) and the pinata game's workspace it holds, laid out as
// the retail build has them. The scene is far larger than the beta's (19088 bytes against 2392): retail embeds most of
// the workspaces the beta pointed at (the lighting, the hit workspaces, the streams, the render manager, the weather).
//
// Every native module names the scene app::appScene_s, so that is the structure's name here and
// scene::sceneMainWorkspace_s is the beta's name for the same type. The workspaces each area of the module owns are in
// its area header (scene_<area>_types.h); this header puts them together at their retail offsets, checked in 32 bit
// pointer mode. Regions no native code reads yet are opaque bytes, sized for the guest; the module that owns one names
// its fields when it goes native.

#include <cstddef>
#include <cstdint>

#include "game/cutscene/cutscene_types.h"
#include "game/ds/ds_types.h"
#include "game/fx/fx_types.h"
#include "game/scene/scene_astar_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_main_types.h"
#include "game/scene/scene_misc_types.h"
#include "game/scene/scene_obj_types.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/scene/scene_pinata_types.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_sfx_types.h"
#include "game/table/table_types.h"
#include "game/weather/weather_types.h"
#include "core/native_ptr.h"

namespace detip::native::scene {

// sceneMode_e: a scene's mode (sceneMainWorkspace_s.mode and the modes asked for).
inline constexpr int32_t kSceneModePlay = 1;
inline constexpr int32_t kSceneModeLoading = 4;
inline constexpr int32_t kSceneModePause = 6;
inline constexpr int32_t kSceneModeKill = 9;

inline constexpr int kSceneWantedModes = 8;

// The bytes of an assetId_s as a scene's name holds it.
inline constexpr uint32_t kSceneNameSize = 0x80;

}  // namespace detip::native::scene

namespace detip::native::app {

// appScene_s: the scene (sceneMainWorkspace_s, 19088 bytes in retail; sceneMainWorkspace_Serialise gives the size).
struct appScene_s {
  char sceneName[scene::kSceneNameSize];  // +0x000 assetId_s, the scene's label
  int32_t nextSceneMode;                  // +0x080 sceneMode_e
  int32_t mode;                           // +0x084
  int32_t wantedMode[scene::kSceneWantedModes];  // +0x088 modes asked for, oldest first
  int32_t numModeChanges;                 // +0x0A8 entries of wantedMode in use
  int32_t lastTickMode;                   // +0x0AC
  int32_t loading;                        // +0x0B0 while set, no mode changes
  int32_t loadingTransitionTicked;        // +0x0B4
  int32_t sceneDataLoaded;                // +0x0B8
  int32_t ticksBeforeFadeUp;              // +0x0BC
  int32_t toggleIndex;                    // +0x0C0 flipped between 0 and 1 after each drawn frame while playing
  int32_t poseIndex;                      // +0x0C4 likewise
  Ptr<pad::padInfo_s> fixedPad;           // +0x0C8 pushed on the pad manager
  scene::sceneActionWorkspace_s action;   // +0x0CC
  scene::sceneAStarWorkspace_s aStar;     // +0x0D4
  scene::sceneControlWorkspace_s control; // +0x0EC
  scene::sceneEffectsWorkspace_s effect;  // +0x10C
  scene::sceneExtentWorkspace_s extent;   // +0x114
  scene::sceneFlagsWorkspace_s flags;     // +0x1B0
  scene::sceneLookAtWorkspace_s lookat;   // +0x1B4
  scene::sceneLightWorkspace_s light;     // +0x1E8
  scene::sceneDepthOfFieldWorkspace_s dof;  // +0x254
  scene::sceneMainKillWorkspace_s kill;   // +0x264
  uint8_t unknown_26C[4];                 // +0x26C
  scene::sceneMainLoadWorkspace_s load;   // +0x270
  scene::sceneMainLoadBackgroundWorkspace_s loadbackground;  // +0x560
  scene::sceneMarkerWorkspace_s marker;   // +0x588
  scene::sceneMultiplayerWorkspace_s multiplayer;  // +0x590
  scene::sceneObjWorkspace_s obj;         // +0x620
  scene::sceneObjDeflectWorkspace_s objdeflect;  // +0x690
  scene::sceneObjHitWorkspaceMain_s objhit;      // +0x718
  scene::scenePartitionCubeWorkspace_s partition;  // +0xA58
  scene::scenePathObjectWorkspace_s pathobject;  // +0xAD4
  scene::sceneRegionWorkspace_s region;   // +0xB08
  scene::sceneSkyDomeWorkspace_s skydome; // +0xB24
  scene::sceneTargetWorkspace_s target;   // +0xBF8
  fx::fxNextGenSceneWorkspace_s fxNextGen;  // +0xC00
  scene::sceneTimerWorkspace_s timer;     // +0xC20
  cutscene::cutsceneMainWorkspace_s cutscene;  // +0xC48 308 bytes in retail
  ds::dsPageList_s skeletonPool;          // +0xD7C the skeleton manager's pool (skeletonManagerOpenSkeleton)
  uint8_t unknown_DAC[4];                 // +0xDAC
  scene::sceneSfxWorkspace_s sfx;         // +0xDB0
  scene::sceneSfxOneShotWorkspace_s sfxOneShot;  // +0xEB8
  ds::dsHandleWorkspace_s handleWorkspace;  // +0xEC8
  scene::sceneStreamWorkspace_s stream;   // +0xEF8
  Ptr<ds::dsList_s> scriptList;           // +0x1190 the scene's asset units
  scene::sceneRenderManagerWorkspace_s renderManager;  // +0x1194 (stage 1 game/rendermanager)
  Fn<scene::sceneRenderSetupCallbackFunc> doneCallback;  // +0x42B0 (scene, out): see scene_pinata_types.h
  int32_t unknown_42B4;                   // +0x42B4 1 from sceneCreate, cleared by the destructor
  uint8_t unknown_42B8[28];               // +0x42B8
  Ptr<void> unknown_42D4;                 // +0x42D4 a buffer the destructor frees
  Ptr<scene::sceneMainLoadSceneControlWorkspace_s> loadscenecontrol;  // +0x42D8 the controllers the scene's data asked for
  weather::weatherObject_s weather;       // +0x42DC
  uint8_t loadUnit[472];                  // +0x4828 assetDbPackageManagerLoadUnit_s (stage 1 game/asset)
  Ptr<scene::sceneMainPinataWorkspace_s> game;  // +0x4A00 the game's own workspace
  uint8_t postParams[124];                // +0x4A04 the scene's post process settings
  int32_t pausedByGuide;                  // +0x4A80
  int32_t pausedByController;             // +0x4A84
  int32_t pausedBySystem;                 // +0x4A88
  uint8_t unknown_4A8C[4];                // +0x4A8C
};

}  // namespace detip::native::app

namespace detip::native::scene {

// The beta's name of the scene.
using sceneMainWorkspace_s = app::appScene_s;

// sceneMainPinataWorkspace_s: the pinata game's workspace (2524 bytes, made by sceneMainPinataConstruct and kept at
// sceneMainWorkspace_s +0x4A00; the serialiser is sceneMainPinataWorkspace_Serialise).
inline constexpr int kScenePinataFlags = 18;
struct sceneMainPinataWorkspace_s {
  Ptr<app::appScene_s> scene;               // +0x000
  Ptr<void> controllers;                    // +0x004
  uint8_t flags[kScenePinataFlags];         // +0x008 all set by the construct
  uint8_t unknown_01A[2];                   // +0x01A
  Ptr<app::appScene_s> flagsScene;          // +0x01C the scene again, set by the construct
  table::tableMainWorkspace_s tables;       // +0x020 set up by sceneMainPinataPostPackageLoad when the garden asks
  scenePinataTargetWorkspace_s targets;     // +0x7D4
  Ptr<scenePinataIMapWorkspace_s> iMap;     // +0x838
  scenePinataLightingWorkspace_s lighting;  // +0x83C held in place (its serialiser saves it as a sub structure)
  scenePinataAStarPPWorkspace_s aStar;      // +0x840
  scenePinataFoodSourceWorkspace_s foodSource;  // +0x87C
  Ptr<rendermanager::rendermanagerScreenMaskManager_s> screenMasks;  // +0x8E0 the render manager's screen masks
  Ptr<garden::gardenMain_s> garden;         // +0x8E4
  scenePinataCursorTargets_s cursorTargets; // +0x8E8 the ui game block: the cursors' displays, targets and pad
  Ptr<generator2::generator2Generator_s> generator;  // +0x9B8
  scenePinataRenderJobs_s renderJobs;       // +0x9BC the animation manager (avatarAnimManagerWorkspace_s)
  int32_t madeAfterBackground;              // +0x9D4 set once sceneMainPinataMakeAfterBackground ran
  Ptr<void> fightGlobal;                    // +0x9D8 the "fightglobal" asset's data, kept open
};

// The name stage 1 and the other native modules gave the pinata workspace.
using scenePinata_s = sceneMainPinataWorkspace_s;

// The names the other native modules gave the scene's workspaces before the scene went native (their pending headers
// forward declare them; those lines go when they include these headers).
using scenePartitionCube_s = scenePartitionCubeWorkspace_s;
using scenePinataIMap_s = scenePinataIMapWorkspace_s;
using scenePinataTargetGroup_s = scenePinataTargetWorkspace_s;
using scenePinataFoodSources_s = scenePinataFoodSourceWorkspace_s;

#if DETIP_NATIVE_POINTER_BITS == 32
// The retail offsets (stage 1 game/scene and game/app, sceneMainWorkspace_Serialise and sceneMainDestruct).
static_assert(offsetof(app::appScene_s, action) == 0xCC && offsetof(app::appScene_s, aStar) == 0xD4 && offsetof(app::appScene_s, control) == 0xEC);
static_assert(offsetof(app::appScene_s, effect) == 0x10C && offsetof(app::appScene_s, extent) == 0x114 && offsetof(app::appScene_s, flags) == 0x1B0);
static_assert(offsetof(app::appScene_s, lookat) == 0x1B4 && offsetof(app::appScene_s, light) == 0x1E8 && offsetof(app::appScene_s, kill) == 0x264);
static_assert(offsetof(app::appScene_s, load) == 0x270 && offsetof(app::appScene_s, loadbackground) == 0x560 && offsetof(app::appScene_s, marker) == 0x588);
static_assert(offsetof(app::appScene_s, multiplayer) == 0x590 && offsetof(app::appScene_s, obj) == 0x620 && offsetof(app::appScene_s, objdeflect) == 0x690);
static_assert(offsetof(app::appScene_s, objhit) == 0x718 && offsetof(app::appScene_s, partition) == 0xA58 && offsetof(app::appScene_s, pathobject) == 0xAD4);
static_assert(offsetof(app::appScene_s, region) == 0xB08 && offsetof(app::appScene_s, skydome) == 0xB24 && offsetof(app::appScene_s, target) == 0xBF8);
static_assert(offsetof(app::appScene_s, fxNextGen) == 0xC00 && offsetof(app::appScene_s, timer) == 0xC20 && offsetof(app::appScene_s, cutscene) == 0xC48);
static_assert(offsetof(app::appScene_s, skeletonPool) == 0xD7C && offsetof(app::appScene_s, sfx) == 0xDB0 && offsetof(app::appScene_s, sfxOneShot) == 0xEB8);
static_assert(offsetof(app::appScene_s, handleWorkspace) == 0xEC8 && offsetof(app::appScene_s, stream) == 0xEF8 && offsetof(app::appScene_s, scriptList) == 0x1190);
static_assert(offsetof(app::appScene_s, renderManager) == 0x1194 && offsetof(app::appScene_s, weather) == 0x42DC && offsetof(app::appScene_s, loadUnit) == 0x4828);
static_assert(offsetof(app::appScene_s, game) == 0x4A00 && offsetof(app::appScene_s, pausedByGuide) == 0x4A80 && sizeof(app::appScene_s) == 19088);

static_assert(offsetof(sceneMainPinataWorkspace_s, tables) == 0x20 && offsetof(sceneMainPinataWorkspace_s, targets) == 2004 && offsetof(sceneMainPinataWorkspace_s, iMap) == 2104);
static_assert(offsetof(sceneMainPinataWorkspace_s, aStar) == 2112 && offsetof(sceneMainPinataWorkspace_s, foodSource) == 2172 && offsetof(sceneMainPinataWorkspace_s, garden) == 2276);
static_assert(offsetof(sceneMainPinataWorkspace_s, cursorTargets) == 2280 && offsetof(sceneMainPinataWorkspace_s, generator) == 2488 && sizeof(sceneMainPinataWorkspace_s) == 2524);
static_assert(offsetof(sceneMainPinataWorkspace_s, flagsScene) == 0x1C && offsetof(sceneMainPinataWorkspace_s, lighting) == 0x83C && offsetof(sceneMainPinataWorkspace_s, screenMasks) == 0x8E0);
static_assert(offsetof(sceneMainPinataWorkspace_s, renderJobs) == 0x9BC && offsetof(sceneMainPinataWorkspace_s, madeAfterBackground) == 0x9D4 && offsetof(sceneMainPinataWorkspace_s, fightGlobal) == 0x9D8);
#endif

}  // namespace detip::native::scene
