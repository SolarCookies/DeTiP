#pragma once

// scene, native: what the main area calls that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules (or the other areas of this module) go native.
//
// A few are not guest functions but fields the original reads or writes inline in structures or globals that have no
// native layout yet (the app's scene stack and pause state, the ui system, the post process settings, the fade, the
// music player, the serialise manager, the sound area's workspaces). They are declared as accessors, with the guest
// address or offset the original uses.

#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/audio/audio.h"
#include "game/draw/draw_types.h"
#include "game/ds/ds_types.h"
#include "game/fx/fx_types.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_main_types.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_sfx.h"
#include "game/ui/ui_system.h"
#include "ml/ml_types.h"
#include "render/render_types.h"
#include "core/native_ptr.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::draw {

struct draw25dSortedList_s;  // the scene's sorted 2.5D list (stage 1 game/draw)

}  // namespace detip::native::draw

namespace detip::native::thread {

struct threadSpinLockNested_s;  // a spin lock the owning thread may take again (stage 1 game/thread)

}  // namespace detip::native::thread

namespace detip::native::avatar {

struct avatarParams_s;  // what an avatar is built from (game/avatar)

// avatarParamsSetModelAid(params, aid) (sub_821EB668): the avatar's model. (Also in marker_pending.h.)
void avatarParamsSetModelAid(avatarParams_s* params, const uint8_t* aid);

}  // namespace detip::native::avatar

namespace detip::native::background {

// backgroundInitParams(params) (sub_821F01A8): avatar parameters for the background the scene loader is making (its
// class, its name and its object definition).
void backgroundInitParams(avatar::avatarParams_s* params);

}  // namespace detip::native::background

namespace detip::native::scene {

struct sceneMainPinataWorkspace_s;

// scene, another area (scene_obj): not yet declared there.

// meOpaquePass(scene, pass, sortList) (sub_82264E38, not decompiled in stage 1): the scene's objects drawn into the
// opaque pass, the 2.5D ones gathered into sortList.
void meOpaquePass(app::appScene_s* scene, uint32_t pass, draw::draw25dSortedList_s* sortList);

// scene, another area (scene_region): not yet declared there.

// scene, another area (scene_sfx): not yet declared there.

// One of the placed sounds' two banks (sceneSfxListUnit_s, 20 bytes from sfx +8).
struct sceneSfxListUnit_s;

// The scene's ambient sounds (sceneSfxSoundSource_s, 20 bytes each from sfx +52, their count at +48): a cue (+0), its
// position (+4) and the cue playing it (+16). Read and written inline.
struct sceneSfxSoundSource_s;

// A one shot sound of the scene's list (its node at +0) and the cue it plays (+12). Read inline.
struct sceneSfxOneShot_s;

// scene, another area (scene_main_pinata): not yet declared there.

}  // namespace detip::native::scene

namespace detip::native::app {

// The app scene ids (appSceneId_e, retail numbering) this area tests.
inline constexpr int32_t kAppSceneIdUIMaster = 2;

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4, its app
// scene id at +16 and its package load unit at +32. Read inline. (The first two also in obj_pending.h and
// scene_control_pending.h.)
inline constexpr uint32_t kAppSceneUnitCount = 5;
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);
asset::assetDbPackageManagerLoadUnit_s* appSceneWorkspaceGetUnitLoadUnit(uint32_t unit);

// The app scene id of a scene (the unit of the scene stack holding it), 29 when none does or for no scene. Inlined.
// (Also in diggablesurface_pending.h.)
int32_t appSceneGetId(const appScene_s* scene);

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene (the scene workspace's +0xC60 unit, its +4), null
// without one. (Also in cam_pending.h.)
appScene_s* appSceneGetActiveScene();

// appSceneGetIsTheDrawnScene(scene) (sub_821C9908). (Also in pinatajuice_pending.h.)
int32_t appSceneGetIsTheDrawnScene(appScene_s* scene);

// appSceneIsScenePackageLoaded(scene) (sub_821CADA0): nonzero once the scene's unit's package is in.
int32_t appSceneIsScenePackageLoaded(appScene_s* scene);

// appSceneKeepGardenTicking(scene) (sub_821CB680): the garden's loading step run while a long load holds the frame.
// (Also in db_pending.h and scene_control_pending.h.)
void appSceneKeepGardenTicking(appScene_s* scene);

// appSceneIsKeepingGardenTicking(scene) (sub_821CB5F0): nonzero while the garden is ticked for another scene.
int32_t appSceneIsKeepingGardenTicking(appScene_s* scene);

// The scene stack's garden tick (appSceneWorkspace_s +0xCB8 enabled, +0xCC8 the performance counter of its last tick).
// Written inline.
int32_t* appSceneWorkspaceGetGardenTickEnabled();
int64_t* appSceneWorkspaceGetGardenTickLast();

// The pause state (appMainPauseWorkspace_s at 0x83D26F5C): its mode (+0, 2 paused). Read inline.
inline constexpr int32_t kAppMainPauseModePaused = 2;
int32_t appMainGetPauseMode();

// appMainPauseDisable (the word at 0x83D26F60): how many holders keep the game from pausing. Written inline. (Also in
// scene_control_pending.h.)
int32_t* appMainGetPauseDisable();

// The no controller test's disables (appMainNoControllerInst +16, the word at 0x82C34508). Written inline. (Also in
// scene_control_pending.h.)
uint32_t* appMainGetNoControllerHaltDisable();

// Whether the guide is up (g_appMainGuideInst, the word at 0x82C33E58) and the no controller state (the first word of
// g_appMainNoControllerInst, 0x82C344F8; 2 while the game is halted for a lost pad). Read inline.
inline constexpr uint32_t kAppMainNoControllerHalted = 2;
uint32_t appMainGetGuideActive();
uint32_t appMainGetNoControllerState();

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in scene_control_pending.h and
// other pending headers.)
float appGetDeltaTick();

// me_24.ticksSceneChange (the word at 0x82C3452C, read by appMainTickPreDraw). Written inline.
uint32_t* appMainGetTicksSceneChange();

// appMainPauseInit() (sub_821C8970): the pause menu's state set up again.
void appMainPauseInit();

// mainQuitToLauncher() (sub_821C3D08, stage 1 game/main): the game left for the launcher that started it.
void mainQuitToLauncher();

}  // namespace detip::native::app

namespace detip::native::audio {

// The cue functions (audioCueGetPlayingStatus, audioCueStop, audioCuePause, audioCueSetVolume, audioPrepare3d,
// audioCuePlayPrepared, audioWavebankUnloadAllUnused) are native in game/audio/audio.h; a cue is the engine's sound
// handle, 0 for none. The music player (g_musicPlayer, 0x83D1DCA8: audioGetMusicPlayer, audioMusicPlayerGetCue and
// audioMusicPlayerGetPaused) is native in the ambient tune controller, entity_scenecontrol_pinata_ambienttune.h.

}  // namespace detip::native::audio

namespace detip::native::cam {

// camMainReset() (sub_821F0570): the main camera back to its default camera. (Also in cam_pending.h.)
void camMainReset();

}  // namespace detip::native::cam

namespace detip::native::cutscene {

struct cutsceneMainWorkspace_s;  // a scene's cutscene workspace (stage 1 game/cutscene)

// cutsceneMainKill(cutscene) (sub_821F8D30): the scene's cutscenes stopped.
void cutsceneMainKill(cutsceneMainWorkspace_s* cutscene);

}  // namespace detip::native::cutscene

namespace detip::native::debug {

// debugHookCall(hook, data) (sub_82200870): the debug hook of the slot called with data when one is set (the debug
// hooks at 0x83D28CF0; retail sets none). The original inlines the call for some slots.
int32_t debugHookCall(uint32_t hook, void* data);

}  // namespace detip::native::debug

namespace detip::native::draw {

// draw25dSortedListDraw(sortList) (sub_82200C70): the sorted 2.5D sprites drawn.
void draw25dSortedListDraw(draw25dSortedList_s* sortList);

// The 2.5D sprite count (g_draw25dSpriteCount, the word at 0x82C3A578), cleared as a scene goes. Written inline.
uint32_t* draw25dGetSpriteCount();

// drawPostProcessDepthOfFieldInit() (sub_82205668): the depth of field set up for a new scene.
void drawPostProcessDepthOfFieldInit();

// The screen fade (drawFade_s, game/draw/draw_types.h), which drawFramebufferTick runs down each frame; reset for a
// new scene.
drawFade_s* drawGetFade();

}  // namespace detip::native::draw

namespace detip::native::light {

// lightShadowInit() (sub_8222BD50): the shadow buffers set up.
void lightShadowInit();

// lightMainDrawRequiredLightShafts(scene) (sub_82229158): the light shafts the scene's lights need drawn.
int32_t lightMainDrawRequiredLightShafts();

// The word after the global light source override (the word at 0x82C3BFA4), cleared by sceneMainInitGame. Written
// inline.
uint32_t* lightShadowGetOverrideSpare();

}  // namespace detip::native::light

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// The live sessions (g_liveSessions, 0x82C4A4D8): the current group's session at +28, null for none. Read inline.
// (Also in avatar_pending.h and diggablesurface_pending.h.)
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state at +12 (0 idle). Read inline. (Also in other pending headers.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

// padInfoRelease(pad) (sub_82254400) and padManagerPop(pad) (sub_82254720, also in scene_misc_pending.h).
void padInfoRelease(padInfo_s* pad);
void padManagerPop(padInfo_s* pad);

// mePadHardwareRumbleEnd(freeList) (sub_82253158): every pad's rumble stopped.
void mePadHardwareRumbleEnd(uint32_t freeList);

// A pad's input state as the pad manager keeps it (40 bytes of its history ring), as far as the screen saver reads it.
struct padInputState_s {
  uint32_t unknown_00;
  uint32_t buttons;       // nonzero while a button is down
  uint32_t triggers;      // nonzero while a trigger is down
  uint8_t unknown_0C[8];
  float leftStickX;
  float leftStickY;
  float rightStickX;
  float rightStickY;
  uint8_t unknown_24[4];
};

// The pads the screen saver watches (g_padManager_Me at 0x83DBCC90, three of 16 bytes: +0 the pad's input history, +4
// nonzero when connected): the latest state of the pad's history ring (the history's block at its +12 less its first
// half word; the ring from +20 of the block, its index first), null when the pad is not connected or has no block.
// Read inline.
inline constexpr uint32_t kPadManagerScreenSaverPads = 3;
const padInputState_s* padManagerGetLatestState(uint32_t pad);

}  // namespace detip::native::pad

namespace detip::native::post {

// The post process settings (postSettings_s, game/draw/draw_types.h), reset by the scene's destructor; its kill
// releases their shared texture.
postSettings_s* postGetSettings();

}  // namespace detip::native::post

namespace detip::native::render {

// The renderer (docs/native_renderer.md 3.3 and 3.14): a texture released, and the frames in flight waited for (the
// guest's D3DResource_Release and D3DDevice_BlockUntilIdle).
void Release(TextureId texture);
void WaitIdle();

// render_DisableUserClipPlanes(device) (sub_82208268): no user clip planes for the passes that follow (the native passes
// carry theirs in View::clip_planes).
void DisableUserClipPlanes();

}  // namespace detip::native::render

namespace detip::native::rendermanager {

// rendermanagerClearLists(renderManager) (sub_82256250): the render manager's job lists emptied.
void rendermanagerClearLists(scene::sceneRenderManagerWorkspace_s* renderManager);

// rendermanagerSystemPinataPurgeJobsOnSceneDestruct(scene) (sub_82534428): the pinata render jobs of the scene dropped.
void rendermanagerSystemPinataPurgeJobsOnSceneDestruct(app::appScene_s* scene);

}  // namespace detip::native::rendermanager

namespace detip::native::script {

// scriptListTick(scene) (sub_8227B6A0): the scene's scripts ticked; nonzero once they are done.
int32_t scriptListTick(app::appScene_s* scene);

}  // namespace detip::native::script

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12): 2 and on while a save is loaded. Read inline. (Also in
// marker_pending.h.)
int32_t serialiseManagerGetStage();

// The serialise manager's load stream (0x82C54BF8: the stream at +116 when +8 is set, a load from the save file, else
// the stream at +120) and its lists of loaded objects by scene kind (dsList2_s, 20 bytes each from +16). Read inline.
serialiseStream_s* serialiseManagerGetLoadStream();
ds::dsList2_s* serialiseManagerGetLoadedObjects(uint32_t index);

// meCloseAssetUnit(block, data) (sub_8227B840; stage 1 game/serialise/serialise_file/serialise_file_bin.cpp): a
// dsListIterateAll callback that closes the asset unit holding the data at +4 of block.
void meCloseAssetUnit(void* block, void* data);

}  // namespace detip::native::serialise

namespace detip::native::support {

// supportPinataTagIsUsable(tag) (sub_825A2168): nonzero when the pinata of tag is in the game. (Also in bif_pending.h
// and marker_pending.h.)
int32_t supportPinataTagIsUsable(int32_t tag);

// supportMarkerListExecute(scene) (sub_8228CAA8): what the scene's markers stand for made.
void supportMarkerListExecute(app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::thread {

// threadSpinLockNestedLock(lock) (sub_8228D8C0) and threadSpinLockNestedUnlock(lock) (sub_8220AEA0, inlined by the
// original). (Also in weather_pending.h.)
void threadSpinLockNestedLock(threadSpinLockNested_s* lock);
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock);

}  // namespace detip::native::thread

namespace detip::native::ui {

// The ui system instance (uiSystemInst_s), uiSystemGetInst, uiSystemDraw, uiSystemTick and uiSystemMessageHandler are
// native: game/ui/ui_system.h.

// uiGameOpenLoadingBorder() (sub_825B4B50): the loading border opened.
void uiGameOpenLoadingBorder();

// The bad profile state beside the ui game's hold count (the word at 0x83DC25E4), cleared before the loading border
// opens. Written inline.
uint32_t* uiGameGetBadProfile();

}  // namespace detip::native::ui

namespace detip::native::video {

// videoMainUpdateUILoadingScreen() (sub_8229B828): the loading screen drawn once more while something waits. (Also in
// fs_pending.h.)
void videoMainUpdateUILoadingScreen();

}  // namespace detip::native::video
