#pragma once

// scene, native: the functions of the main area that have native versions, by the source file they mirror (the
// scene's mode and the requests to change it, the screen saver's pads and time out, the scene's serialiser, its
// destructor, its draw passes, leaving it, loading it, its tick, its background and the controllers its data lists).
// Each is marked with its guest symbol where it is defined. The pinata game's parts of scene_main are the pinata area's.
//
// The callbacks the game installs on every scene and the scene hooks are native blocks made cleared on first use
// (sceneMainGetGameCallbacks, sceneMainGetHooks); main fills them.
//
// Not as on the guest: sceneMainDrawScene's ui pass sets no device state (the renderer's records carry their own,
// docs/native_renderer.md 4.3), and the render manager's targets the destructor releases are render::TextureIds.

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/scene/scene_main_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::draw {

struct draw25dSortedList_s;  // the scene's sorted 2.5D list (stage 1 game/draw)

}  // namespace detip::native::draw

namespace detip::native::scene {

// scene_main.cpp
int32_t sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(app::appScene_s* scene);  // not playing, or leaving play, and not about to play
int32_t sceneMainIsLoading(app::appScene_s* scene);                                 // the mode is one of the two loading modes
void sceneMainSetMode(app::appScene_s* scene, int32_t mode);                              // a mode change queued
int32_t sceneMainIsPausedBySystem(app::appScene_s* scene);                          // the guide, a lost pad or the system holds it
sceneMainGameCallbacks_s* sceneMainGetGameCallbacks();                                    // native only: the game's callbacks (0x82C4E554)
sceneMainHooks_s* sceneMainGetHooks();                                                    // native only: the scene hooks (0x82C4EB34)
sceneSetupScriptAidHookFunc sceneMainGetScriptAidHook();                                  // native only: the hooks' +4, null when not set
sceneSetupScriptHookFunc sceneMainGetScriptHook();                                        // native only: the hooks' +8, null when not set

// scene_main/scene_main_construct.cpp
app::appScene_s* sceneCreate(const char* sceneName, int32_t id, int32_t startMode, uint32_t unused);         // a new scene of the label starting in startMode, its game workspace made
void sceneMainScreenSaverReadPads();                                                       // the screen saver's activity flags from the pads
void sceneMainScreenSaverTimedOut();                                                       // quit to the launcher, or wait again
void sceneCutsceneSetBlendState(int32_t state);                                            // the screen saver's blend moved to state
int32_t sceneMainWorkspace_Serialise(serialise::serialiseStream_s* stream, app::appScene_s* scene);  // the scene saved or loaded

// scene_main/scene_main_destruct.cpp
void sceneMainDestruct(app::appScene_s* scene);  // everything the scene holds released, then the scene freed

// scene_main/scene_main_init.cpp
void sceneMainDrawScene(app::appScene_s* scene, uint32_t pass, draw::draw25dSortedList_s* sortList);  // pass 0 the scene, pass 1 the ui
void sceneMainInitGame();                                                                             // once before the first scene

// scene_main/scene_main_kill.cpp
void sceneMainKillExitScene(sceneMainKillWorkspace_s* kill, app::appScene_s* scene);  // the scene left and the assets purged

// scene_main/scene_main_load.cpp
void sceneMainLoadCreateObjects(sceneMainLoadWorkspace_s* load, app::appScene_s* scene);           // the scene's objects made once its data is in
void sceneMainLoadMarkersFromSceneAid(sceneMarkerWorkspace_s* markerWorkspace, const uint8_t* aid);  // the marker list of a markers aid

// scene_main/scene_main_tick.cpp
int32_t sceneMainTickScene(app::appScene_s* scene);              // the scene's tick by its mode; 0 once it quits
int32_t sceneMainTickSceneChanges(app::appScene_s* scene);       // the modes asked for carried out
void sceneMainPostTickScenePart1(app::appScene_s* scene);        // the controllers and avatars made in the tick begun
void sceneMainPostTickScene(app::appScene_s* scene);             // sounds, streams, the clock, the ui, the purges
void meSetSceneMode(app::appScene_s* scene, int32_t mode);       // one queued mode change carried out
void mePauseSceneAudio(app::appScene_s* scene, int32_t pause);   // the scene's sounds paused or resumed

// scene_main/scene_main_load/scene_main_load_background.cpp
void meCreate(uint32_t unused);  // the background object read back from the load stream
void sceneMainLoadBackgroundCreateBackground(sceneMainLoadBackgroundWorkspace_s* background, const uint8_t* paramsAid, const uint8_t* modelAid, const uint8_t* animAid, const uint8_t* animEventsAid);  // the scene's background object

// scene_main/scene_main_load/scene_main_load_scenecontrol.cpp
int32_t sceneMainLoadSceneController(app::appScene_s* scene, const uint8_t* paramsAid);  // a controller added to the ones the scene makes

}  // namespace detip::native::scene
