#pragma once

// scene, native: the scene main area's structures (scene_main.cpp and scene_main/, the pinata parts aside): killing a
// scene and loading it (its package's bundles, its background and the controllers its data lists), the part of its
// render manager it releases, and the callbacks the game installs on every scene. Names follow the beta PDB; where it
// has none, they are proposed from what the stage 1 code does with the field. The screen saver this area moves is the
// control area's sceneScreenSaver_s.

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/scene/scene_fwd.h"
#include "render/render_types.h"
#include "core/native_ptr.h"

namespace detip::native::scene {

// sceneMode_e's other values (scene_types.h has play, loading, pause and kill), by their beta names.
inline constexpr int32_t kSceneModeStop = 0;
inline constexpr int32_t kSceneModeStep = 2;
inline constexpr int32_t kSceneModeTransitionOut = 3;
inline constexpr int32_t kSceneModeTransitionIn = 5;
inline constexpr int32_t kSceneModeReset = 7;
inline constexpr int32_t kSceneModeQuit = 8;
inline constexpr int32_t kSceneModeNetTransfer = 10;

// The bytes of an assetId_s as the load workspaces keep it.
inline constexpr uint32_t kSceneAidSize = 8;

// sceneMainKillWorkspace_s: the scene's kill state (sceneMainWorkspace_s +0x264, 8 bytes).
struct sceneMainKillWorkspace_s {
  Ptr<app::appScene_s> scene;
  int32_t killActive;  // set while sceneMainKillExitScene runs
};

// A package load unit in the guest's 472 bytes (assetDbPackageManagerLoadUnit_s, stage 1 game/asset). The asset
// module's native unit is smaller than the guest's, so the bytes past it are spare; the scene keeps the guest's room so
// the workspace keeps its retail layout.
inline constexpr uint32_t kSceneLoadUnitGuestSize = 0x1D8;
union sceneMainLoadUnit_u {
  asset::assetDbPackageManagerLoadUnit_s unit;
  uint8_t guestBytes[kSceneLoadUnitGuestSize];
};

static_assert(sizeof(asset::assetDbPackageManagerLoadUnit_s) <= kSceneLoadUnitGuestSize);

// sceneMainLoadWorkspace_s: the scene's load state (sceneMainWorkspace_s +0x270, 752 bytes in retail; the beta's is its
// first word alone). Retail adds the stream of bundles the loading mode works through (sceneStreamLoadNextBundle): a
// load unit, the bundles' aids, the next one and their count, and whether one is loading.
inline constexpr int kSceneLoadBundles = 32;
struct sceneMainLoadWorkspace_s {
  int32_t loadActive;  // set when the loading mode is entered, cleared once the objects are made
  uint8_t unknown_004[4];
  sceneMainLoadUnit_u loadUnit;                             // +0x008 the bundle being loaded
  uint8_t bundleAids[kSceneLoadBundles][kSceneAidSize];    // +0x1E0
  uint32_t nextBundle;                                      // +0x2E0
  uint32_t numBundles;                                      // +0x2E4
  int32_t bundleLoading;                                    // +0x2E8 the load unit has a bundle in flight
  int32_t streamStarted;                                    // +0x2EC set by the first loading tick
};

// sceneMainLoadBackgroundWorkspace_s: the background's load (sceneMainWorkspace_s +0x560, 40 bytes in retail; the beta
// points at it): the aids the background object is made from, which the scene's data fills in.
struct sceneMainLoadBackgroundWorkspace_s {
  Ptr<app::appScene_s> scene;
  uint8_t unknown_04[4];
  uint8_t modelAid[kSceneAidSize];       // +0x08
  uint8_t animAid[kSceneAidSize];        // +0x10
  uint8_t animEventsAid[kSceneAidSize];  // +0x18 the default animation's events (avatarParams_s.animName)
  uint8_t paramsAid[kSceneAidSize];      // +0x20 the background's objparams; none when 0
};

// sceneMainLoadSceneControlWorkspace_s: the controllers a loading scene's data asked for (the beta's pointer of that
// name; retail keeps it at sceneMainWorkspace_s +0x42D8), made by sceneMainLoadSceneController on the first and freed
// once the controllers are made (392 bytes). The places are not checked.
inline constexpr int kSceneLoadSceneControllers = 48;
struct sceneMainLoadSceneControlWorkspace_s {
  uint8_t controllerAids[kSceneLoadSceneControllers][kSceneAidSize];
  uint32_t numControllers;  // +0x180
  uint8_t unknown_184[4];
};

// The callbacks the game installs on every scene (0x82C4E554, 28 bytes; main sets them to the pinata game's
// functions; names proposed). Each is called only when set.
using sceneMainGameInitFunc = void (*)();
using sceneMainGameConstructFunc = sceneMainPinataWorkspace_s* (*)(app::appScene_s* scene);
using sceneMainGameDestructFunc = void (*)(app::appScene_s* scene, sceneMainPinataWorkspace_s* game);
using sceneMainGameTickFunc = void (*)(app::appScene_s* scene);
using sceneMainGameSetModeFunc = void (*)(app::appScene_s* scene, int32_t mode);
struct sceneMainGameCallbacks_s {
  Fn<sceneMainGameInitFunc> init;                // sceneMainPinataInit, before appSceneInit sets up the units
  Fn<sceneMainGameConstructFunc> construct;      // sceneMainPinataConstruct, from sceneCreate
  Fn<sceneMainGameDestructFunc> destruct;        // sceneMainPinataDestruct, from sceneMainDestruct
  Fn<sceneMainGameTickFunc> tick;                // nullsub_1, every scene tick
  Fn<sceneMainGameTickFunc> tickPlay;            // sceneMainPinataTickPlay, every tick in play
  Fn<sceneMainGameSetModeFunc> setMode;          // an empty function, on every mode change
  Fn<sceneMainGameInitFunc> resetToStartOfGame;  // sceneMainPinataResetToStartOfGame, after appSceneInit
};

// The scene hooks (the static block at 0x82C4EB34, 16 bytes; main sets them; names proposed): +0 called when a scene
// starts loading, +4 told the aid of the script sceneSetupEnterScene opens, +8 the script it ran, +12 called as a scene
// goes. Each is called only when set.
using sceneMainHookFunc = void (*)();
using sceneSetupScriptAidHookFunc = void (*)(const uint8_t* aid);
using sceneSetupScriptHookFunc = void (*)(const void* script);
struct sceneMainHooks_s {
  Fn<sceneMainHookFunc> loading;
  Fn<sceneSetupScriptAidHookFunc> scriptAid;
  Fn<sceneSetupScriptHookFunc> script;
  Fn<sceneMainHookFunc> kill;
};

// sceneRenderManagerWorkspace_s: the scene's render manager (sceneMainWorkspace_s +0x1194, 12572 bytes in retail; stage
// 1 game/rendermanager), as far as the scene's destructor reads it: six rows of two render targets, 48 bytes apart.
inline constexpr int kSceneRenderManagerTargetRows = 6;
inline constexpr int kSceneRenderManagerTargetColumns = 2;
struct sceneRenderManagerTargetRow_s {
  render::TextureId targets[kSceneRenderManagerTargetColumns];
  uint8_t unknown_08[40];
};
struct sceneRenderManagerWorkspace_s {
  sceneRenderManagerTargetRow_s targetRows[kSceneRenderManagerTargetRows];
  uint8_t unknown_120[12284];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneMainKillWorkspace_s) == 8 && sizeof(sceneMainLoadWorkspace_s) == 0x2F0 && sizeof(sceneMainLoadBackgroundWorkspace_s) == 0x28);
static_assert(offsetof(sceneMainLoadWorkspace_s, bundleAids) == 0x1E0 && offsetof(sceneMainLoadWorkspace_s, numBundles) == 0x2E4 && offsetof(sceneMainLoadWorkspace_s, streamStarted) == 0x2EC);
static_assert(offsetof(sceneMainLoadBackgroundWorkspace_s, modelAid) == 0x08 && offsetof(sceneMainLoadBackgroundWorkspace_s, paramsAid) == 0x20);
static_assert(sizeof(sceneMainLoadSceneControlWorkspace_s) == 392 && sizeof(sceneMainGameCallbacks_s) == 28);
static_assert(sizeof(sceneRenderManagerTargetRow_s) == 48 && sizeof(sceneRenderManagerWorkspace_s) == 12572 && sizeof(sceneMainHooks_s) == 16);
#endif

}  // namespace detip::native::scene
