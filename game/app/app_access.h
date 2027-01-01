#pragma once

// app, native: the reads of the scene and of the scene stack that other native modules made inline in the original
// and declared as accessors in their pending headers before the app went native (native only and unmarked: the
// original reads each field in place). Each comment gives the retail offset the original reads. Defined in
// app_access.cpp.

#include <cstdint>

#include "game/scene/scene_fwd.h"

namespace detip::native::ds {

struct dsLinkedListNode_s;

}  // namespace detip::native::ds

namespace detip::native::asset {

struct assetDbPackageManagerLoadUnit_s;  // a package load unit (game/asset)

}  // namespace detip::native::asset

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::marker {

struct markerList_s;  // a level's markers (game/marker)

}  // namespace detip::native::marker

namespace detip::native::pinata {

struct pinataClockState_s;  // the garden's game clock (stage 1 game/pinata)

}  // namespace detip::native::pinata

namespace detip::native::scene {

struct sceneRenderManagerWorkspace_s;  // the scene's render jobs (scene_main_types.h)
struct scenePinataCursorTargets_s;     // the pinata game's cursors (scene_pinata_types.h)

}  // namespace detip::native::scene

namespace detip::native::table {

struct tableAnimPerches_s;      // the animation perch table (game/table)
struct tableStrategyWeights_s;  // a strategy weights table (game/table)

}  // namespace detip::native::table

namespace detip::native::app {

struct appSceneCallbacks_s;  // the scene stack's callbacks as the scene module fills them (scene_pinata_pending.h)
struct appSceneSlot_s;       // the name the ui gave a unit of the scene stack (appSceneUnit_s)

// The scene stack (appSceneWorkspace_s, the guest's at 0x83D26F70). Its units are five of 504 bytes from +0x90, a unit's
// first word its parent, +4 its scene, +8 its unload flag, +12 its tick when inactive flag and +16 its id.

// The scene of the drawn unit (reallyActiveScene, +0xC64), null without one: the names the store, the strategies, the
// awards, the camera and the scene controls gave it.
appScene_s* appSceneGetActiveSlotScene();
appScene_s* appSceneGetCurrentScene();
appScene_s* appSceneGetReallyActiveScene();
appScene_s* appSceneGetViewedScene();
appScene_s* appSceneWorkspaceGetGardenScene();

// The scene of the active unit (activeScene, +0xC60), null without one.
appScene_s* appSceneWorkspaceGetCurrentScene();

// The scene of the first unit with the id (appSceneGetThreadWorkspace, inlined), null when none has it; the avatars
// call the id a state.
appScene_s* appSceneGetSceneById(int32_t id);
appScene_s* appSceneGetSceneInState(int32_t state);

// The id of the unit holding scene (appSceneGetThreadId, inlined): kAppSceneIdNone when none does or for no scene.
int32_t appSceneGetId(const appScene_s* scene);

// A unit by index, as the ui names it, and its id (+16), its scene (+4) and its tick when inactive flag (+12).
appSceneSlot_s* appSceneGetSlot(uint32_t index);
int32_t appSceneSlotGetId(const appSceneSlot_s* slot);
appScene_s* appSceneSlotGetScene(const appSceneSlot_s* slot);
void appSceneSlotSetWord12(appSceneSlot_s* slot, uint32_t value);

// A unit's id (+16) and scene (+4), by index.
int32_t appSceneStackGetUnitId(uint32_t unit);
appScene_s* appSceneStackGetUnitScene(uint32_t unit);
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);
void appSceneWorkspaceSetUnitType(uint32_t unit, int32_t type);

// A unit's unload flag (+8, 0 while it shows), whether it has a parent (its first word, which its callers read as "in
// use") and its load unit (+0x20).
int32_t appSceneWorkspaceGetUnitState(uint32_t unit);
int32_t appSceneWorkspaceGetUnitInUse(uint32_t unit);
asset::assetDbPackageManagerLoadUnit_s* appSceneWorkspaceGetUnitLoadUnit(uint32_t unit);

// The workspace's transition flags (+0x80 tickTransitionIn, +0x84 tickTransitionOut), the garden tick under a child
// scene (+0xCB8 enabled, +0xCC8 the time of its last tick) and the words the shop names for a kick from a trap garden
// (+0xCB8 again as the menu flag, +0xCD0 as the refresh flag).
int32_t* appSceneWorkspaceGetTickTransitionIn();
int32_t* appSceneWorkspaceGetTickTransitionOut();
int32_t* appSceneWorkspaceGetGardenTickEnabled();
int64_t* appSceneWorkspaceGetGardenTickLast();
uint32_t* appSceneWorkspaceGetMenuFlag();
uint32_t* appSceneWorkspaceGetRefreshFlag();

// The garden's extra tick turned off and kept off through the next live tick (+0xCB8 cleared, +0xCD0 set), as the
// original does inline when an open journal is closed (JournalBorder::CloseOpenJournal) or a user is kicked.
void appSceneWorkspaceStopGardenTick();

// The scene stack's callbacks (+0xC70 to +0xC98) as the scene module's appSceneCallbacks_s lays them out.
appSceneCallbacks_s* appSceneGetCallbacks();

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. The marker list's name for it takes the scene as non const.
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);
avatar::avatarInst_s* appSceneGetBackgroundAvatar(appScene_s* scene);

// The scene's first actor (the actor list's first node at +1652, 2400 into the actor), null for none.
avatar::avatarInst_s* appSceneGetFirstPinata(const appScene_s* scene);

// The first node of the scene's avatar list (+1572, obj.avatarListSentinel.nextPtr; the nodes at avatar +2320), the
// actor list's sentinel (+1648) and the controllers' sentinel (+0xEC).
ds::dsLinkedListNode_s* appSceneGetFirstAvatarNode(const appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetFirstWaitingAvatarNode(const appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetFirstPinataNode(const appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetActorList(appScene_s* scene);
ds::dsLinkedListNode_s* appSceneGetControlList(appScene_s* scene);

// The workspaces embedded in the scene.
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);                  // +0xD4
scene::sceneExtentWorkspace_s* appSceneGetExtent(appScene_s* scene);                         // +0x114
scene::sceneLookAtWorkspace_s* appSceneGetLookAtWorkspace(appScene_s* scene);                // +0x1B4
scene::scenePartitionCubeWorkspace_s* appSceneGetPartition(appScene_s* scene);               // +0xA58
scene::sceneRegionWorkspace_s* appSceneGetGardenRegions(const appScene_s* scene);            // +0xB08
scene::sceneTimerWorkspace_s* appSceneGetTimer(appScene_s* scene);                           // +0xC20
scene::sceneSfxWorkspace_s* appSceneGetSfxWorkspace(appScene_s* scene);                      // +0xDB0
scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene);                        // +0xEF8
scene::sceneRenderManagerWorkspace_s* appSceneGetRenderManager(appScene_s* scene);           // +0x1194

// The function the scene's draw mode comes from (+0x42B0, its doneCallback: scene_pinata_types.h), set by a scene's
// controller that draws in a mode of its own (the shops' slot machine, which installs one that gives mode 1).
void appSceneSetDoneCallback(appScene_s* scene, void (*callback)(appScene_s* scene, uint32_t* mode));

// The first of the scene's regions (region.regionList, +0xB0C) with the region id, null when none has it (a loop the
// original inlines).
scene::sceneRegion_s* appSceneFindRegionById(appScene_s* scene, uint32_t regionId);

// Single fields.
const marker::markerList_s* appSceneGetMarkerList(const appScene_s* scene);                  // +0x588 marker.list
int32_t appSceneGetMode(const appScene_s* scene);                                            // +0x84 mode
int32_t appSceneGetShowing(const appScene_s* scene);                                         // +0x84 mode (1 while it plays)
int32_t appSceneGetWord132(const appScene_s* scene);                                         // +0x84 mode (9 while it goes)
void appSceneSetNextSceneMode(appScene_s* scene, int32_t mode);                              // +0x80 nextSceneMode
uint32_t appSceneGetElapsedTicks(const appScene_s* scene);                                   // +0xC38 timer.elapsedTicks
uint32_t appSceneGetTimeSteps(const appScene_s* scene);                                      // +0xC40 timer.timeStep.count

// The pinata game's workspace (+0x4A00): its visitor generator (+0x9B8), cursors (+0x8E8) and the cursor shown (their
// +0x14; null without a scene), food sources (+0x87C), target groups (+0x7D4), the competitor order counter (the flag
// byte at +0x17), the animation perch table (+0x7BC) and the strategy weights table of an id (+0x24 + 24 * id).
generator2::generator2Generator_s* appSceneGetGenerator(const appScene_s* scene);
scene::scenePinataCursorTargets_s* appSceneGetPinataCursors(appScene_s* scene);
cursor::cursorInst_s* appSceneGetPinataCursor(const appScene_s* scene);
scene::scenePinataFoodSourceWorkspace_s* appSceneGetPinataFoodSources(appScene_s* scene);
scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene);
uint8_t* appSceneGetCompetitorOrderCounter(appScene_s* scene);
const table::tableAnimPerches_s* appSceneGetAnimPerches(const appScene_s* scene);
const table::tableStrategyWeights_s* appSceneGetStrategyWeights(const appScene_s* scene, uint32_t id);

// The garden of the pinata game's workspace (+0x8E4): its game clock (+0x4B04) and the seconds it has been played
// (+0x4DFC).
pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene);
float appSceneGetGardenClock(const appScene_s* scene);

}  // namespace detip::native::app
