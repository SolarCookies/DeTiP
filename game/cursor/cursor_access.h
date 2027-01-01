#pragma once

// cursor access, native: the accessors other native modules declared for the cursor's fields while the cursor had no
// native version (each module's pending header names the stage 1 offset it reads or writes inline). They are not stage
// 1 functions (no DETIP_DECOMP symbol), so none is marked. Each is defined over the cursor's native layout
// (cursor_types.h) with exactly the signature the declaring modules use, so every spelling a module chose is kept.
//
// Some modules name a cursor structure by another name: the cursor's target (+220) as a display, its camera (+216) as a
// control, its tool (+4040) as A* data or a ui's task, and its marker (+224) as a holder or a ui. Those names are
// declared here as views: opaque structures whose pointers are the native structure's, reinterpreted.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

// Views other modules declared for cursor structures (never defined; see the accessors below).
struct cursorDisplay_s;     // the cursor's target (cursorTarget_s, cursor +220)
struct cursorControl_s;     // the cursor's camera (cursorCamera_s, cursor +216)
struct cursorAStarData_s;   // the cursor's tool (cursorTool_s, cursor +4040)
struct cursorUiTask_s;      // a tool (cursorTool_s) as the frontend reaches it through the marker's cursor
struct cursorUi_s;          // the cursor's marker (cursorMarker_s, cursor +224)

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: the object, its scene and its keys
// ---------------------------------------------------------------------------------------------------------------------

const obj::objInst_s* cursorInstAsObj(const cursorInst_s* cursor);
const obj::gameIdComplete_s* cursorInstGetGameId(const cursorInst_s* cursor);
int32_t cursorInstGetWord8(const cursorInst_s* cursor);
app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor);
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);
uint8_t cursorInstGetBox(const cursorInst_s* cursor);
int8_t cursorInstGetSlot(const cursorInst_s* cursor);
int32_t cursorInstGetSessionMember(const cursorInst_s* cursor);
uint32_t cursorInstGetKey(const cursorInst_s* cursor);
uint8_t cursorInstGetPlayerKey(const cursorInst_s* cursor);
uint8_t cursorInstGetOwnerKey(const cursorInst_s* cursor);
uint8_t cursorInstGetRemoteKey(const cursorInst_s* cursor);
void cursorInstSetOwnerKey(cursorInst_s* cursor, uint8_t key);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its controls and their pad
// ---------------------------------------------------------------------------------------------------------------------

cursorController_s* cursorInstGetController(const cursorInst_s* cursor);
pad::padInfo_s* cursorInstGetPad(const cursorInst_s* cursor);
uint32_t cursorInstGetPadUser(const cursorInst_s* cursor);
uint32_t cursorInstGetUserIndex(cursorInst_s* cursor);
uint32_t cursorInstGetUiUser(cursorInst_s* cursor);
uint32_t cursorInstGetPadButtons(const cursorInst_s* cursor);
void cursorInstSetControlMode(cursorInst_s* cursor, uint32_t mode);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its camera
// ---------------------------------------------------------------------------------------------------------------------

cursorCamera_s* cursorInstGetCamera(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCameraAvatar(cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetAvatar(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetPointerAvatar(const cursorInst_s* cursor);
cursorControl_s* cursorInstGetControl(cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its target, marker, area, surface monitor, cookie cutter and look at
// ---------------------------------------------------------------------------------------------------------------------

cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTarget(cursorInst_s* cursor);
cursorTarget_s* cursorInstGetTargets(cursorInst_s* cursor);
cursorTarget_s* cursorInstGetBagTargets(const cursorInst_s* cursor);
cursorTargetInfo_s* cursorInstGetTargetInfo(cursorInst_s* cursor);
cursorDisplay_s* cursorInstGetDisplay(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetHeldAvatar(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetDisplayAvatar(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetMarkerAvatar(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetTalker(const cursorInst_s* cursor);
void cursorInstSetTarget(cursorInst_s* cursor, avatar::avatarInst_s* avatar);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
cursorUi_s* cursorInstGetUi(const cursorInst_s* cursor);
cursorArea_s* cursorInstGetArea(cursorInst_s* cursor);
cursorSurfaceMonitor_s* cursorInstGetSurfaceMonitor(const cursorInst_s* cursor);
cursorCookieCutter_s* cursorInstGetShape(const cursorInst_s* cursor);
scene::sceneLookAt_s* cursorInstGetLookAt(const cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: the couch flag (+1280) under each module's name for it
// ---------------------------------------------------------------------------------------------------------------------

int32_t cursorInstGetRemote(const cursorInst_s* cursor);
int32_t cursorInstGetIsRemote(const cursorInst_s* cursor);
int32_t cursorInstGetHasPartner(const cursorInst_s* cursor);
int32_t cursorInstHasPartner(const cursorInst_s* cursor);
int32_t cursorInstIsPartnered(const cursorInst_s* cursor);
int32_t cursorInstIsSecondPlayer(const cursorInst_s* cursor);
int32_t cursorInstGetIgnoreType(const cursorInst_s* cursor);
int32_t cursorInstGetTutorialFlag(const cursorInst_s* cursor);
uint32_t cursorInstGetCookieCutter(const cursorInst_s* cursor);
int32_t* cursorInstGetUsesPartner(cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its info scene, busy count, locks and the count of locks set
// ---------------------------------------------------------------------------------------------------------------------

int32_t* cursorInstGetXuiScene(cursorInst_s* cursor);
uint32_t* cursorInstGetFinderScene(cursorInst_s* cursor);
uint32_t* cursorInstGetHijackCount(cursorInst_s* cursor);
int32_t* cursorInstGetHeldByTalk(cursorInst_s* cursor);
int32_t* cursorInstGetTargetHeld(cursorInst_s* cursor);
uint32_t* cursorInstGetLock(cursorInst_s* cursor, uint32_t index);
int32_t* cursorInstGetFrontendHeld(cursorInst_s* cursor);
int32_t* cursorInstGetCameraLocked(cursorInst_s* cursor);
int32_t* cursorInstGetInDialog(cursorInst_s* cursor);
int32_t* cursorInstGetHeldByWateredAnimal(cursorInst_s* cursor);
int32_t* cursorInstGetHeldByAnimal(cursorInst_s* cursor);
uint32_t* cursorInstGetShopVisit(cursorInst_s* cursor, uint32_t visit);
uint32_t* cursorInstGetShopReturned(cursorInst_s* cursor);
uint32_t* cursorInstGetInteracting(cursorInst_s* cursor);
uint32_t* cursorInstSubGardenMarked(cursorInst_s* cursor);
uint32_t* cursorInstGetHeld(cursorInst_s* cursor);
int32_t* cursorInstGetBagHeld(cursorInst_s* cursor);
int32_t* cursorInstGetInfoViewHeld(cursorInst_s* cursor);
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor);
int32_t* cursorInstGetCameraLockCount(cursorInst_s* cursor);
uint32_t* cursorInstGetLockCount(cursorInst_s* cursor);
uint32_t* cursorInstGetHeldCount(cursorInst_s* cursor);
uint32_t* cursorInstGetAnimalLockCount(cursorInst_s* cursor);
uint32_t* cursorInstGetInteractionCount(cursorInst_s* cursor);
uint32_t* cursorInstGetShopReturnCount(cursorInst_s* cursor);
uint32_t* cursorInstGetShopVisitCount(cursorInst_s* cursor);
uint32_t* cursorInstSubGardenMarkCount(cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: the cookie cutter's state, the player slot, the deflection flag and the help
// ---------------------------------------------------------------------------------------------------------------------

uint32_t* cursorInstKey(cursorInst_s* cursor);
int32_t cursorInstGetLinkMode(const cursorInst_s* cursor);
uint32_t* cursorInstCamera(cursorInst_s* cursor);
int32_t cursorInstGetRankFlag(const cursorInst_s* cursor);
int32_t cursorInstGetHelpMode(const cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its movement
// ---------------------------------------------------------------------------------------------------------------------

ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor);
const ml::mlVec* cursorInstGetDropPosition(cursorInst_s* cursor);
ml::mlVec* cursorInstGetPosCopy(cursorInst_s* cursor);
ml::mlVec* cursorInstGetLastPos(cursorInst_s* cursor);
float* cursorInstGetSpeedScale(cursorInst_s* cursor);
float* cursorInstGetToolValue(cursorInst_s* cursor);
float cursorInstGetTurboScale(const cursorInst_s* cursor);
uint32_t* cursorInstTurbo(cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its tool and the crate it unpacks
// ---------------------------------------------------------------------------------------------------------------------

cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor);
Ptr<cursorTool_s>* cursorInstGetToolSlot(cursorInst_s* cursor);
int32_t cursorInstGetToolType(const cursorInst_s* cursor);
uint32_t* cursorInstGetToolReopenKind(cursorInst_s* cursor);
uint32_t* cursorInstGetToolReopen(cursorInst_s* cursor);
const cursorAStarData_s* cursorInstGetAStarData(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCrate(const cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its parameters and dead reckoning
// ---------------------------------------------------------------------------------------------------------------------

float cursorInstGetFocusReach(const cursorInst_s* cursor);
int8_t cursorInstGetUser(const cursorInst_s* cursor);
int8_t cursorInstGetPadByte(const cursorInst_s* cursor);
int32_t cursorInstGetBusy(const cursorInst_s* cursor);
float cursorInstGetSizeBlend(const cursorInst_s* cursor);

// ---------------------------------------------------------------------------------------------------------------------
// cursorMain_s: the scene's cursors
// ---------------------------------------------------------------------------------------------------------------------

cursorInst_s* cursorMainGetFirstCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetFirstCursor(cursorMain_s* cursors);
cursorInst_s* cursorMainGetLocalCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetSecondCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetPartnerCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetPlayerCursor(cursorMain_s* cursors, uint32_t player);

// ---------------------------------------------------------------------------------------------------------------------
// cursorControls_s (cursorController_s)
// ---------------------------------------------------------------------------------------------------------------------

cursorInst_s* cursorControllerGetCursor(const cursorController_s* controller);
obj::objInst_s* cursorControllerGetPlayer(const cursorController_s* controller);
int32_t cursorControllerGetState(const cursorController_s* controller);
int32_t cursorControllerGetPlayerCount(const cursorController_s* controller);
float cursorControllerGetValue(const cursorController_s* controller);
const float* cursorControllerGetTiltAxis(const cursorController_s* controller);
const float* cursorControllerGetZoomAxis(const cursorController_s* controller);
uint32_t cursorControllerGetUser(cursorController_s* controller);

// ---------------------------------------------------------------------------------------------------------------------
// cursorTarget_s and cursorTargetInfo_s
// ---------------------------------------------------------------------------------------------------------------------

cursorInst_s* cursorTargetGetHolder(const cursorTarget_s* target);
int32_t* cursorTargetMode(cursorTarget_s* target);
int32_t* cursorTargetPrevMode(cursorTarget_s* target);
avatar::avatarInst_s* cursorTargetGetAvatar(const cursorTarget_s* target);
cursorTargetList_s* cursorTargetGetList(const cursorTarget_s* target);
avatar::avatarInst_s* cursorTargetInfoGetAvatar(const cursorTargetInfo_s* target);

// ---------------------------------------------------------------------------------------------------------------------
// cursorTool_s
// ---------------------------------------------------------------------------------------------------------------------

cursorInst_s* cursorToolGetCursor(const cursorTool_s* tool);
cursorInst_s* cursorToolGetOwner(const cursorTool_s* tool);
int32_t cursorToolGetKind(const cursorTool_s* tool);
int32_t cursorToolGetType(const void* tool);
avatar::avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool);
int32_t cursorToolGetState(const cursorTool_s* tool);
uint32_t cursorToolGetExtra(const cursorTool_s* tool);

// ---------------------------------------------------------------------------------------------------------------------
// cursorArea_s
// ---------------------------------------------------------------------------------------------------------------------

uint32_t cursorAreaGetVertexCount(const cursorArea_s* area);
cursorAreaVertex_s* cursorAreaGetVertex(cursorArea_s* area, uint32_t index);
const ml::mlVec* cursorAreaVertexGetPos(const cursorAreaVertex_s* vertex);
int32_t* cursorAreaShowsSpades(cursorArea_s* area);
void cursorAreaSetSpade(cursorArea_s* area, avatar::avatarInst_s* spade);

// ---------------------------------------------------------------------------------------------------------------------
// The views
// ---------------------------------------------------------------------------------------------------------------------

avatar::avatarInst_s* cursorDisplayGetAvatar(const cursorDisplay_s* display);
void cursorDisplaySetCrateGroup(cursorDisplay_s* display, int32_t group);
avatar::avatarInst_s* cursorControlGetActor(cursorControl_s* control);
uint32_t cursorAStarDataGetChanged(const cursorAStarData_s* data);
int32_t cursorUiTaskGetKind(const cursorUiTask_s* task);

}  // namespace detip::native::cursor
