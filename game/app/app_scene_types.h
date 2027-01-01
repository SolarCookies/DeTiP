#pragma once

// app, native (stage 2): the scene stack's structures (stage 1 game/app/app_scene_types.h): the app's five scene
// units, the unit being pushed and the scene callbacks. The scene itself (sceneMainWorkspace_s) is the scene module's
// appScene_s (game/scene/scene_types.h).
//
// Same field order as the guest, little endian, every guest address a Ptr and every callback an Fn, so in 32 bit
// pointer mode the sizes and offsets are the guest's (checked below).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::app {

// The modes of sceneMode_e the app scene code asks for.
inline constexpr int32_t kSceneModePlay = 1;
inline constexpr int32_t kSceneModeLoading = 4;
inline constexpr int32_t kSceneModePause = 6;
inline constexpr int32_t kSceneModeKill = 9;

// The scene ids (appSceneId_e) the retail code tests. Retail ids are shifted from the beta's: 29 is what a lookup of
// an unknown scene answers.
inline constexpr int32_t kAppSceneIdGarden = 1;
inline constexpr int32_t kAppSceneIdUIMaster = 2;
inline constexpr int32_t kAppSceneIdNone = 29;

// The two trap areas (the sub gardens, each pushed with the thread its signpost's stats give), the shops' interiors (36
// General Store to 44 Langston, by service plus 36; no scene is pushed with 35). docs/native_budget.md 2.7 has how each
// was identified.
inline constexpr int32_t kAppSceneIdPinarctic = 33;
inline constexpr int32_t kAppSceneIdDessertDesert = 34;
inline constexpr int32_t kAppSceneIdShopFirst = 36;
inline constexpr int32_t kAppSceneIdShopLangston = 44;
inline constexpr int32_t kAppSceneIdShopEnd = 45;

// The bytes of a scene label (assetId_s as text).
inline constexpr uint32_t kAppSceneNameSize = 0x80;

// appSceneUnit_s: one scene of the stack (appSceneUnit_Serialise, appScenePush). The beta's is 0xD0 bytes; retail adds
// a word at +0x1C and its load unit grew.
struct appSceneUnit_s {
  Ptr<appScene_s> parent;    // +0x00 the scene that pushed this one
  Ptr<appScene_s> scene;     // +0x04 null for a free unit
  int32_t unload;            // +0x08 set by appScenePop, unloaded by appSceneTickSceneChanges
  int32_t tickIfNotActive;   // +0x0C
  int32_t id;                // +0x10 appSceneId_e
  int32_t makeActive;        // +0x14 onInit.makeActive
  int32_t startMode;         // +0x18 onInit.startMode, sceneMode_e
  uint8_t unknown_1C[4];     // +0x1C
  asset::assetDbPackageManagerLoadUnit_s loadUnit;  // +0x20
};

inline constexpr int kAppSceneUnitCount = 5;

// The scene callbacks (appSceneSetCallbacks fills them): most take the scene, the kill callbacks and the demoted
// callback its label (the guest passes the scene, whose label is its first field).
using appSceneCallback = void (*)(appScene_s* scene);
using appSceneNameCallback = void (*)(const char* sceneName);

// appSceneWorkspace_s: the scene stack (the guest's at 0x83D26F70; appSceneWorkspace_Serialise gives it 0xCD8 bytes).
struct appSceneWorkspace_s {
  char nextSceneName[kAppSceneNameSize];        // +0x000 the label of the scene being pushed
  int32_t tickTransitionIn;                     // +0x080
  int32_t tickTransitionOut;                    // +0x084
  int32_t exitToLauncher;                       // +0x088
  uint8_t unknown_08C[4];                       // +0x08C
  appSceneUnit_s scenes[kAppSceneUnitCount];    // +0x090
  appSceneUnit_s nextScene;                     // +0xA68 the unit appScenePush fills, copied into a free unit on load
  Ptr<appSceneUnit_s> activeScene;              // +0xC60
  Ptr<appSceneUnit_s> reallyActiveScene;        // +0xC64 the drawn one
  Ptr<appSceneUnit_s> wantedActiveScene;        // +0xC68 made active at the next appSceneTickSceneChanges
  int32_t skipDrawFrames;                       // +0xC6C
  Fn<appSceneCallback> sceneLoadCallback;       // +0xC70
  Fn<appSceneNameCallback> sceneKillCallback;   // +0xC74
  Fn<appSceneNameCallback> sceneFinalKillCallback;  // +0xC78 when the last scene went
  Fn<appSceneCallback> initCallback;            // +0xC7C
  Fn<appSceneCallback> tickCallback;            // +0xC80
  Fn<appSceneCallback> postTickCallback;        // +0xC84
  Fn<appSceneCallback> preDrawCallback;         // +0xC88
  Fn<appSceneCallback> drawCallback;            // +0xC8C
  Fn<appSceneCallback> postDrawCallback;        // +0xC90
  Fn<appSceneCallback> promotedCallback;        // +0xC94
  Fn<appSceneNameCallback> demotedCallback;     // +0xC98
  uint8_t unknown_C9C[0x1C];                    // +0xC9C
  int32_t gardenTickEnabled;                    // +0xCB8 the garden keeps ticking under a child scene
  int32_t gardenTickInProgress;                 // +0xCBC
  int32_t mainDrawPassesEnabled;                // +0xCC0
  uint8_t unknown_CC4[4];                       // +0xCC4
  alignas(8) int64_t gardenTickLast;            // +0xCC8 the clock of the last extra garden tick
  int32_t gardenTickStaysOff;                   // +0xCD0 the next live tick leaves the garden tick off (then clears it)
  uint8_t unknown_CD4[4];                       // +0xCD4
};

// What the scene stack tells a scene's controllers and the ui (objMsg 181 demoted, 182 promoted, 183 a demoted scene
// told which scene is active now).
inline constexpr uint32_t kMsgSceneDemoted = 181;
inline constexpr uint32_t kMsgScenePromoted = 182;
inline constexpr uint32_t kMsgDemotedSceneOfPromotedScene = 183;

struct appSceneMsg_s {
  obj::objMsg_s header;            // +0x00
  Ptr<appScene_s> scene;           // +0x04 the scene the message is about
  Ptr<appScene_s> activeScene;     // +0x08 183 only: the active scene
};

// appTickerDelayed_s: a call made after a number of ticks (appTickerDelayed_Serialise gives it 12 bytes).
using appTickerDelayedFunc = void (*)(void* data);
struct appTickerDelayed_s {
  uint32_t ticks;
  Ptr<void> data;  // passed to callBack
  Fn<appTickerDelayedFunc> callBack;
};

// appTickerWorkspace_s (name proposed; Me_24, the guest's at 0x82C34528, 252 bytes): the app's tick counter, which
// appMainTickPreDraw steps once a frame: the frames since boot, the frames since the last scene change (the scene
// kill clears it), the game seconds (the real lengths of the frames added up, which animated textures and the
// leaderboards run on) and the calls waiting a number of ticks, each counted down and made when it reaches 0.
inline constexpr int kAppTickerDelayedCount = 20;
struct appTickerWorkspace_s {
  uint32_t ticks;             // +0x00 Me_24.ticks
  uint32_t ticksSceneChange;  // +0x04 me_24.ticksSceneChange
  float secs;                 // +0x08 Me_24.secs
  appTickerDelayed_s delayArray[kAppTickerDelayedCount];  // +0x0C Me_24.delayArray, 0 ticks for a free entry
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The native load unit is smaller than the guest's (its section load is native), so only the offsets before it are the
// guest's; the units and what follows them shift by the difference.
static_assert(offsetof(appSceneUnit_s, loadUnit) == 0x20 && offsetof(appSceneWorkspace_s, scenes) == 0x90);
static_assert(sizeof(appTickerDelayed_s) == 0xC && sizeof(appSceneMsg_s) == 0xC && sizeof(appTickerWorkspace_s) == 0xFC);
#endif

}  // namespace detip::native::app
