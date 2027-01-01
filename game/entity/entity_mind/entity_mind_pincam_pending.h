#pragma once

// entity mind pincam, native: what the native pincam mind files call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the cursor, its camera, marker,
// controller and player, the pad, the ui's safe area) and guest globals other modules own are declared as accessors
// with the offset or address the original uses. Declarations other pending headers already have are repeated here word
// for word.

#include <cstdint>

#include "game/actor/actor_mind_types.h"
#include "game/obj/obj_types.h"
#include "lib/maths/maths.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in actor_pending.h.)
float appGetDeltaTick();

// The scene's first background (pinatabgInst_s): its node at +1644 (obj.backgroundListSentinel.nextPtr) is 2400 into
// it; null when there is none. (Also in scene_obj_pending.h and others.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace

// The garden's scene (its +0). Read inline. (Also in avatar_pending.h and bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (Also in cam_pending.h and others.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (Also in actor_pending.h and others.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied (+268: its +8 cleared, its +12 its +4) and its
// owner's lock word for its slot (+0, +264, the owner's +664 words) cleared. (Also in avatar_pending.h.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

}  // namespace detip::native::scene

namespace detip::native::cursor {

struct cursorInst_s;        // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;      // a cursor's marker
struct cursorCamera_s;      // a cursor's camera
struct cursorControls_s;  // what drives a cursor
using cursorController_s = cursorControls_s;

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box. (Also in
// scene_region_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// cursorCameraSetTargetInfo(camera, pitch, distance, height, yaw, snap) (sub_822C2748): the cursor camera aimed.
void cursorCameraSetTargetInfo(cursorCamera_s* camera, const float* pitch, const float* distance, const float* height, const float* yaw, uint32_t snap);

// cursorMarkerGetActiveToken(marker) (sub_822DF958): the cursor whose token is active on the marker.
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// A cursor's marker (+224), whether it is driven remotely (+1280, which the couch camera ranks by and which marks a
// cursor with a partner) and its position (+3924). Read inline. (Also in scene_pinata_saving_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor);

// A cursor's controller (+212), camera (+216), the XUI scene it shows (+3656, -1 for none), the flag that ranks it
// (+3868), its reach (+4148) and the reach that sizes the couch camera's focus (+5008). Read inline.
cursorController_s* cursorInstGetController(const cursorInst_s* cursor);
cursorCamera_s* cursorInstGetCamera(const cursorInst_s* cursor);
int32_t* cursorInstGetXuiScene(cursorInst_s* cursor);
int32_t cursorInstGetRankFlag(const cursorInst_s* cursor);
float cursorInstGetReach(const cursorInst_s* cursor);
float cursorInstGetFocusReach(const cursorInst_s* cursor);

// A cursor camera's distance (+32), height (+36), yaw (+40) and pitch (+88). Read inline.
float cursorCameraGetDistance(const cursorCamera_s* camera);
float cursorCameraGetHeight(const cursorCamera_s* camera);
float cursorCameraGetYaw(const cursorCamera_s* camera);
float cursorCameraGetPitch(const cursorCamera_s* camera);

// A marker's holder's players (the holder at +8, its +4040: null, or the words whose +4 is 2 with two players) and the
// two players' cursors (+36 and +40). Read inline.
const int32_t* cursorMarkerGetHolderPlayers(const cursorMarker_s* marker);
cursorInst_s* cursorMarkerGetFirstCursor(const cursorMarker_s* marker);
cursorInst_s* cursorMarkerGetSecondCursor(const cursorMarker_s* marker);

// A controller's player (+4, an object: its id's key and save give whether it is local), its player
// count (+12) and its two camera stick axes: zoom (+100) and tilt (+80), each the axis's value, a word, its
// sensitivity and its sign for a local player. Read inline.
obj::objInst_s* cursorControllerGetPlayer(const cursorController_s* controller);
int32_t cursorControllerGetPlayerCount(const cursorController_s* controller);
const float* cursorControllerGetZoomAxis(const cursorController_s* controller);
const float* cursorControllerGetTiltAxis(const cursorController_s* controller);

}  // namespace detip::native::cursor

namespace detip::native::support {

// supportCamMapPosToPixel(position, pixel, onScreen, a) (sub_8228AD38): a world position's pixel on screen.
uint32_t supportCamMapPosToPixel(const ml::mlVec* pos, float* out, uint32_t* onScreen, uint32_t mapped);

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with

// uiSystemMessageHandler(msg) (sub_8228E258). (Also in award_pending.h and others.)
uint32_t uiSystemMessageHandler(void* msg);

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8). Read inline. (Also in
// scene_pinata_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// uiXuiSystemSceneClose(system, scene, owner) (sub_82298080): an XUI scene closed.
uint32_t uiXuiSystemSceneClose(uiXuiSystem_s* system, uint32_t* handle);

// The title safe area the couch camera fits two players in: its width (+32) and height (+36) of the block at
// 0x83A561A0, and the bar at its bottom (the float at 0x83E9CDFC). Read inline.
float uiSafeAreaGetWidth();
float uiSafeAreaGetHeight();
float uiSafeAreaGetBar();

}  // namespace detip::native::ui

namespace detip::native::frame_rate {

// Stage 1's frame rate fixes (its support/frame_rate.h, no guest function): whether decompiled code steps its per
// frame logic by time, the frame's seconds as the game steps by them, how many console frames (30 Hz) a span is, and a
// share of a gap closed once per console frame as the share closed over a span. Native has no such layer yet.
bool Enabled();
float FrameSeconds();
float ConsoleFrames(float seconds);
float ShareOver(float share, float seconds);

}  // namespace detip::native::frame_rate

namespace detip::native::entity {

// Entity functions converted alongside.

// entityMindActorMindTick(mind, pad) (sub_8238F858): the actor mind's tick, which the pad control and pincam minds use
// as their own (stage 1 entity_mind_pinata_animal_achievegoal_flyaround.cpp).
void entityMindActorMindTick(actor::actorMindInst_s* mind, pad::padInfo_s* pad);

}  // namespace detip::native::entity
