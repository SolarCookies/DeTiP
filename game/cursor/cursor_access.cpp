// cursor_access, native: the accessors other native modules declared for the cursor's fields while the cursor had no
// native version (cursor_access.h). Native only and unmarked: the original reads and writes each field inline. Every
// definition keeps the declaring modules' signature; a comment names the field and the modules that declare it.
//
// Where a module asks for a word as another integer type of the same size (a uint32_t pointer to an int32_t field),
// the field is handed out reinterpreted, which is the same in both pointer modes. Where a chain runs through the
// cursor's camera or target, a cursor without one gives null, as the guest's read near address 0 gives 0.

#include "game/cursor/cursor_access.h"

#include "game/cursor/cursor_marker_types.h"

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_camera_pending.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_pinata_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

// A lock word of cursorLocks_s, and the words modules reach by index: the six from +3728 the credits set and clear
// (index 0 to 5), and the two pending shop visits the garden keeps (+3776 and +3780).
using LockField = int32_t cursorLocks_s::*;

constexpr LockField kIndexedLocks[] = {&cursorLocks_s::unknown_3728, &cursorLocks_s::unknown_372C, &cursorLocks_s::unknown_3730, &cursorLocks_s::unknown_3734, &cursorLocks_s::unknown_3738, &cursorLocks_s::unknown_373C};
constexpr LockField kShopVisitLocks[] = {&cursorLocks_s::unknown_3776, &cursorLocks_s::busy};

// The controls' inputs the pincam reads as its camera axes: the fourth (the yaw input) as the tilt, the fifth (one the
// schemes fill) as the zoom.
constexpr uint32_t kTiltInput = kCursorInputYaw;
constexpr uint32_t kZoomInput = 4;

// The scene's two players' cursors by player: the box's main cursor (+20), then its couch cursor (+24).
constexpr Ptr<cursorInst_s> cursorMain_s::* kPlayerCursors[] = {&cursorMain_s::main, &cursorMain_s::couch};

// A signed word handed out as the unsigned word it is on the guest.
uint32_t* AsWord(int32_t* field) {
  return reinterpret_cast<uint32_t*>(field);
}

// The camera avatar of a cursor's camera (+216, its +0), null without a camera (only the main cursor has one).
avatarInst_s* CameraAvatar(const cursorInst_s* cursor) {
  const cursorCamera_s* camera = cursor->camera;
  return camera != nullptr ? camera->avatar.get() : nullptr;
}

// The avatar a cursor's target holds (+220, its +12), null without a target.
avatarInst_s* TargetAvatar(const cursorInst_s* cursor) {
  const cursorTarget_s* target = cursor->target;
  return target != nullptr ? target->info.avatar.get() : nullptr;
}

// The native structures behind the views other modules declared.
const cursorTarget_s* TargetOf(const cursorDisplay_s* display) {
  return reinterpret_cast<const cursorTarget_s*>(display);
}

cursorTarget_s* TargetOf(cursorDisplay_s* display) {
  return reinterpret_cast<cursorTarget_s*>(display);
}

const cursorTool_s* ToolOf(const void* tool) {
  return static_cast<const cursorTool_s*>(tool);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: the object, its scene and its keys
// ---------------------------------------------------------------------------------------------------------------------

// The cursor as an object (+0). The spade.
const obj::objInst_s* cursorInstAsObj(const cursorInst_s* cursor) {
  return &cursor->base.objInstance;
}

// The object's game id (+20: its key at +22, its save at +24). The crate.
const obj::gameIdComplete_s* cursorInstGetGameId(const cursorInst_s* cursor) {
  return &cursor->base.objInstance._id.complete;
}

// The word at +8, the object's tag (objInst_s.tag). The support label.
int32_t cursorInstGetWord8(const cursorInst_s* cursor) {
  return static_cast<int32_t>(cursor->base.objInstance.tag);
}

// The scene (+108, base.scene). The spade, the garden, the support garden and the support shop.
app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor) {
  return cursor->base.scene;
}

// The session key (+172, sessionKey) as the byte it is. The cursor avatar, the pinata animal body, the money, the
// packet, the spade and the trick stick.
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->sessionKey);
}

// The session key (+172, sessionKey) as the box's byte. The sub garden, strategy id01 and the support shop.
uint8_t cursorInstGetBox(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->sessionKey);
}

// The session key (+172, sessionKey) as the player's slot. The garden.
int8_t cursorInstGetSlot(const cursorInst_s* cursor) {
  return cursor->sessionKey;
}

// The session key (+172, sessionKey) sign extended. The store.
int32_t cursorInstGetSessionMember(const cursorInst_s* cursor) {
  return cursor->sessionKey;
}

// The session key (+172, sessionKey) zero extended, as the byte load gives it. The bif plant and the crate.
uint32_t cursorInstGetKey(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->sessionKey);
}

// The player key (+173, playerKey). The money and the garden.
uint8_t cursorInstGetPlayerKey(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->playerKey);
}

// The player key (+173, playerKey) as the owning box's key. The spade and the watering can.
uint8_t cursorInstGetOwnerKey(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->playerKey);
}

// The player key (+173, playerKey) as the key of the box driving the cursor. The support label.
uint8_t cursorInstGetRemoteKey(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->playerKey);
}

// The player key (+173, playerKey) written. The scene control misc.
void cursorInstSetOwnerKey(cursorInst_s* cursor, uint8_t key) {
  cursor->playerKey = static_cast<int8_t>(key);
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its controls and their pad
// ---------------------------------------------------------------------------------------------------------------------

// The controls (+212, controls). The pincam mind and the spade.
cursorController_s* cursorInstGetController(const cursorInst_s* cursor) {
  return cursor->controls;
}

// The controls' pad (+212, its +8). The scene control misc, the support crate and the support world.
pad::padInfo_s* cursorInstGetPad(const cursorInst_s* cursor) {
  return cursor->controls->pad;
}

// The user of the controls' pad (+212, its +8, asked through the pad's function at +260). The bag and the signpost.
uint32_t cursorInstGetPadUser(const cursorInst_s* cursor) {
  return pad::padInfoGetUser(cursor->controls->pad);
}

// The user of the controls' pad, as cursorInstGetPadUser. The prop.
uint32_t cursorInstGetUserIndex(cursorInst_s* cursor) {
  return pad::padInfoGetUser(cursor->controls->pad);
}

// The user of the controls' pad, as cursorInstGetPadUser. The show.
uint32_t cursorInstGetUiUser(cursorInst_s* cursor) {
  return pad::padInfoGetUser(cursor->controls->pad);
}

// The buttons of the controls' pad's current frame (the frame's +12). The ui competition.
uint32_t cursorInstGetPadButtons(const cursorInst_s* cursor) {
  return pad::padInfoGetCurrentFramePressed(cursor->controls->pad);
}

// The controls' word at +136 (frozen, the ticks left with input held off) written. The ui journal alerts (called from
// the alerts bar).
void cursorInstSetControlMode(cursorInst_s* cursor, uint32_t mode) {
  cursor->controls->frozen = mode;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its camera
// ---------------------------------------------------------------------------------------------------------------------

// The camera (+216, camera). The pincam mind, the house block and the support garden.
cursorCamera_s* cursorInstGetCamera(const cursorInst_s* cursor) {
  return cursor->camera;
}

// The camera's avatar (+216, its +0). The ui avatar, the fight, strategy id01, the scene saving and the support world.
avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor) {
  return CameraAvatar(cursor);
}

// The camera's avatar (+216, its +0). The animal strategy.
avatarInst_s* cursorInstGetCameraAvatar(cursorInst_s* cursor) {
  return CameraAvatar(cursor);
}

// The camera's avatar (+216, its +0) as the avatar the cursor drives. The helper characters, the scene region and the
// support sweet.
avatarInst_s* cursorInstGetAvatar(const cursorInst_s* cursor) {
  return CameraAvatar(cursor);
}

// The camera's avatar (+216, its +0) as the avatar the cursor points with. The support actor.
avatarInst_s* cursorInstGetPointerAvatar(const cursorInst_s* cursor) {
  return CameraAvatar(cursor);
}

// The camera (+216) as the show's control, whose first word is the actor (cursorCamera_s.avatar). The show.
cursorControl_s* cursorInstGetControl(cursorInst_s* cursor) {
  return reinterpret_cast<cursorControl_s*>(cursor->camera.get());
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its target, marker, area, surface monitor, cookie cutter and look at
// ---------------------------------------------------------------------------------------------------------------------

// The target (+220, target). The bag, the scene control misc, the frontend, the packet, the spade, the trick stick and
// the watering can.
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor) {
  return cursor->target;
}

// The target (+220, target). The store.
cursorTarget_s* cursorInstGetTarget(cursorInst_s* cursor) {
  return cursor->target;
}

// The target (+220, target). The support actor.
cursorTarget_s* cursorInstGetTargets(cursorInst_s* cursor) {
  return cursor->target;
}

// The target (+220, target), which the avatar finder ticks for the bag tool. The ui competition.
cursorTarget_s* cursorInstGetBagTargets(const cursorInst_s* cursor) {
  return cursor->target;
}

// The target's info (+220, its +12). The declaring modules read the info's avatar 12 bytes into the target; the native
// info starts there, so cursorTargetInfoGetAvatar reads its avatar at the info's +0. The pincam body, the pinata actor
// accessory and the show.
cursorTargetInfo_s* cursorInstGetTargetInfo(cursorInst_s* cursor) {
  cursorTarget_s* target = cursor->target;
  return target != nullptr ? &target->info : nullptr;
}

// The target (+220) as the avatar display other modules open (a view of cursorTarget_s). The crate, the pinata actor
// and the support shop.
cursorDisplay_s* cursorInstGetDisplay(const cursorInst_s* cursor) {
  return reinterpret_cast<cursorDisplay_s*>(cursor->target.get());
}

// The avatar the target holds (+220, its +12), null without either. The slot machine and the support garden (the
// garden declares it too, meaning the attached avatar at +1260).
avatarInst_s* cursorInstGetHeldAvatar(const cursorInst_s* cursor) {
  return TargetAvatar(cursor);
}

// The avatar the target holds (+220, its +12), null without a target. The pinata juice.
avatarInst_s* cursorInstGetDisplayAvatar(const cursorInst_s* cursor) {
  return TargetAvatar(cursor);
}

// The avatar the target holds (+220, its +12) as the one the cursor talks to. The ui journal alerts.
avatarInst_s* cursorInstGetTalker(const cursorInst_s* cursor) {
  return TargetAvatar(cursor);
}

// The avatar the cursor targets (+1264, targetAvatar) written. The show.
void cursorInstSetTarget(cursorInst_s* cursor, avatarInst_s* avatar) {
  cursor->targetAvatar = avatar;
}

// The marker (+224, marker). The ui avatar, the bag, the crate, the cursor avatar, the pincam body and mind, the scene
// control misc, the garden, the sub garden, strategies id01 and id11, the money, the scene saving, the seed, the
// signpost, the spade, and the support animal, avatar, garden, msg and shop.
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor) {
  return cursor->marker;
}

// The marker (+224, marker). The scene control garden, strategy id02, the pinata actor accessory, the slot machine,
// the store, and the support actor and label.
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor) {
  return cursor->marker;
}

// The marker (+224) as the frontend's cursor ui (a view of cursorMarker_s). The frontend.
cursorUi_s* cursorInstGetUi(const cursorInst_s* cursor) {
  return reinterpret_cast<cursorUi_s*>(cursor->marker.get());
}

// The area (+228, area). The spade and the support animal.
cursorArea_s* cursorInstGetArea(cursorInst_s* cursor) {
  return &cursor->area;
}

// The surface monitor (+1244, surfaceMonitor). The bag and the spade.
cursorSurfaceMonitor_s* cursorInstGetSurfaceMonitor(const cursorInst_s* cursor) {
  return cursor->surfaceMonitor;
}

// The cookie cutter (+1248, cookieCutter) as the cursor's shape. The cursor avatar.
cursorCookieCutter_s* cursorInstGetShape(const cursorInst_s* cursor) {
  return cursor->cookieCutter;
}

// The look at (+1268, lookAt). The move strategy.
scene::sceneLookAt_s* cursorInstGetLookAt(const cursorInst_s* cursor) {
  return cursor->lookAt;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: the couch flag (+1280, couch) under each module's name for it
// ---------------------------------------------------------------------------------------------------------------------

// As whether the cursor is driven remotely. The ui avatar, the bag, the crate, the cursor avatar, the pincam body and
// mind, strategy id01, the scene saving, the spade, and the support animal, garden, msg and world.
int32_t cursorInstGetRemote(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether another box drives the cursor. The support label.
int32_t cursorInstGetIsRemote(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether the cursor has a partner. The house block and the support actor.
int32_t cursorInstGetHasPartner(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether the cursor has a partner. The scene control misc.
int32_t cursorInstHasPartner(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether the cursor forwards to its partner. The show.
int32_t cursorInstIsPartnered(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether the cursor is the second player's. The helper characters and the support sweet.
int32_t cursorInstIsSecondPlayer(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As the cursor's ignore type. Strategy id09.
int32_t cursorInstGetIgnoreType(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether the cursor's actions are rewarded (stage 1 reads +1280 before the tutorial's reward). The bif plant.
int32_t cursorInstGetTutorialFlag(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As the cookie cutter mode, under which a dig spawns the cutter's cells. The garden.
uint32_t cursorInstGetCookieCutter(const cursorInst_s* cursor) {
  return static_cast<uint32_t>(cursor->couch);
}

// As whether the couch cursor is the one shopping (the shop border's other cursor, the credits' user, the ignore list's
// second cursor). The garden's shops.
int32_t cursorInstIsCouch(const cursorInst_s* cursor) {
  return cursor->couch;
}

// As whether the partner cursor stands for this one, read and written. The animal strategy.
int32_t* cursorInstGetUsesPartner(cursorInst_s* cursor) {
  return &cursor->couch;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its info scene, busy count, locks and the count of locks set
// ---------------------------------------------------------------------------------------------------------------------

// The info scene's handle (+3656, infoScene), -1 for none. The pincam mind and the support garden.
int32_t* cursorInstGetXuiScene(cursorInst_s* cursor) {
  return &cursor->infoScene;
}

// The info scene's handle (+3656, infoScene) as the avatar finder's scene. The ui competition.
uint32_t* cursorInstGetFinderScene(cursorInst_s* cursor) {
  return AsWord(&cursor->infoScene);
}

// The count of hijacks and talks (+3660, busyCount). The mate.
uint32_t* cursorInstGetHijackCount(cursorInst_s* cursor) {
  return &cursor->busyCount;
}

// The talk lock (+3696, locks.talk). Strategy id11.
int32_t* cursorInstGetHeldByTalk(cursorInst_s* cursor) {
  return &cursor->locks.talk;
}

// The target talk lock (+3724, locks.targetTalk). The spade.
int32_t* cursorInstGetTargetHeld(cursorInst_s* cursor) {
  return &cursor->locks.targetTalk;
}

// The lock words from +3728 by index (locks.unknown_3728 to unknown_373C, index 0 to 5). The show (called from the
// credits).
uint32_t* cursorInstGetLock(cursorInst_s* cursor, uint32_t index) {
  return AsWord(&(cursor->locks.*kIndexedLocks[index]));
}

// The lock word at +3752 (locks.unknown_3740), the frontend's hold. The frontend.
int32_t* cursorInstGetFrontendHeld(cursorInst_s* cursor) {
  return &cursor->locks.unknown_3740;
}

// The camera lock (+3756, locks.cameraLock). The scene control misc.
int32_t* cursorInstGetCameraLocked(cursorInst_s* cursor) {
  return &cursor->locks.cameraLock;
}

// The screen lock (+3760, locks.screen), set while a dialog holds the cursor. The support world.
int32_t* cursorInstGetInDialog(cursorInst_s* cursor) {
  return &cursor->locks.screen;
}

// The watered animal lock (+3768, locks.wateredAnimal). Strategy id09.
int32_t* cursorInstGetHeldByWateredAnimal(cursorInst_s* cursor) {
  return &cursor->locks.wateredAnimal;
}

// The animal lock (+3772, locks.animal). Strategy id09.
int32_t* cursorInstGetHeldByAnimal(cursorInst_s* cursor) {
  return &cursor->locks.animal;
}

// The two pending shop visits by index (+3776 locks.unknown_3776, +3780 locks.busy). The garden.
uint32_t* cursorInstGetShopVisit(cursorInst_s* cursor, uint32_t visit) {
  return AsWord(&(cursor->locks.*kShopVisitLocks[visit]));
}

// The busy lock (+3780, locks.busy) as the shop return flag. The slot machine.
uint32_t* cursorInstGetShopReturned(cursorInst_s* cursor) {
  return AsWord(&cursor->locks.busy);
}

// The lock word at +3784 (locks.unknown_3784), set while the cursor interacts. The support actor.
uint32_t* cursorInstGetInteracting(cursorInst_s* cursor) {
  return AsWord(&cursor->locks.unknown_3784);
}

// The lock word at +3800 (locks.unknown_3800) as the sub garden's mark. The sub garden.
uint32_t* cursorInstSubGardenMarked(cursorInst_s* cursor) {
  return AsWord(&cursor->locks.unknown_3800);
}

// The lock word at +3800 (locks.unknown_3800) as the held item. The support garden.
uint32_t* cursorInstGetHeld(cursorInst_s* cursor) {
  return AsWord(&cursor->locks.unknown_3800);
}

// The bag lock (+3812, locks.bag). The bag.
int32_t* cursorInstGetBagHeld(cursorInst_s* cursor) {
  return &cursor->locks.bag;
}

// The lock word at +3816 (locks.unknown_3816), the info screen's hold on the view. The ui avatar info screen.
int32_t* cursorInstGetInfoViewHeld(cursorInst_s* cursor) {
  return &cursor->locks.unknown_3816;
}

// The count of locks set (+3832, holdCount). Strategy id11 (the bag, the spade, the frontend and the ui avatar info
// screen declare it returning uint32_t*, which cannot be defined beside this one).
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor) {
  return &cursor->holdCount;
}

// The count of locks set (+3832, holdCount). The scene control misc and the support world.
int32_t* cursorInstGetCameraLockCount(cursorInst_s* cursor) {
  return &cursor->holdCount;
}

// The count of locks set (+3832, holdCount). The show.
uint32_t* cursorInstGetLockCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// The count of locks set (+3832, holdCount). The support garden.
uint32_t* cursorInstGetHeldCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// The count of locks set (+3832, holdCount). Strategy id09.
uint32_t* cursorInstGetAnimalLockCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// The count of locks set (+3832, holdCount). The support actor.
uint32_t* cursorInstGetInteractionCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// The count of locks set (+3832, holdCount). The slot machine.
uint32_t* cursorInstGetShopReturnCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// The count of locks set (+3832, holdCount). The garden.
uint32_t* cursorInstGetShopVisitCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// The count of locks set (+3832, holdCount). The sub garden.
uint32_t* cursorInstSubGardenMarkCount(cursorInst_s* cursor) {
  return AsWord(&cursor->holdCount);
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: the cookie cutter's state, the player slot, the deflection flag and the help
// ---------------------------------------------------------------------------------------------------------------------

// The cookie cutter's state (+3848, cutterState) as the sub garden's key. The sub garden.
uint32_t* cursorInstKey(cursorInst_s* cursor) {
  return AsWord(&cursor->cutterState);
}

// The cookie cutter's state (+3848, cutterState) as the link mode. The support world.
int32_t cursorInstGetLinkMode(const cursorInst_s* cursor) {
  return cursor->cutterState;
}

// The player slot (+3856, playerSlot) as the sub garden's camera word. The sub garden.
uint32_t* cursorInstCamera(cursorInst_s* cursor) {
  return AsWord(&cursor->playerSlot);
}

// The deflection flag (+3868, deflectionFlag), which ranks the cursor. The pincam mind.
int32_t cursorInstGetRankFlag(const cursorInst_s* cursor) {
  return cursor->deflectionFlag;
}

// Whether the help shows (+3920, help). The spade.
int32_t cursorInstGetHelpMode(const cursorInst_s* cursor) {
  return cursor->help;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its movement
// ---------------------------------------------------------------------------------------------------------------------

// The position (+3924, position). The bag, the fertiliser, the sub garden, the money, the move strategy, the packet,
// the show, the spade, and the support animal, garden and shop.
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor) {
  return &cursor->position;
}

// The position (+3924, position). The ui competition and competition lobby, the pincam body and mind, and the scene
// saving.
const ml::mlVec* cursorInstGetPosition(const cursorInst_s* cursor) {
  return &cursor->position;
}

// The position (+3924, position) as the drop point. The store.
const ml::mlVec* cursorInstGetDropPosition(cursorInst_s* cursor) {
  return &cursor->position;
}

// The destination (+3936, destination) as the copy of the position. The frontend.
ml::mlVec* cursorInstGetPosCopy(cursorInst_s* cursor) {
  return &cursor->destination;
}

// The destination (+3936, destination) as the last position. The show.
ml::mlVec* cursorInstGetLastPos(cursorInst_s* cursor) {
  return &cursor->destination;
}

// The speed scale (+4000, speedScale). The fertiliser and the watering can.
float* cursorInstGetSpeedScale(cursorInst_s* cursor) {
  return &cursor->speedScale;
}

// The speed scale (+4000, speedScale) as the value the tool shows. The spade.
float* cursorInstGetToolValue(cursorInst_s* cursor) {
  return &cursor->speedScale;
}

// The turbo ring scale (+4032, turboRingScale). The sub garden.
float cursorInstGetTurboScale(const cursorInst_s* cursor) {
  return cursor->turboRingScale;
}

// Whether the turbo is on (+4036, boosted). The sub garden.
uint32_t* cursorInstTurbo(cursorInst_s* cursor) {
  return AsWord(&cursor->boosted);
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its tool and the crate it unpacks
// ---------------------------------------------------------------------------------------------------------------------

// The tool (+4040, tool), null for none. The bag, the packet, the spade and the trick stick.
cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor) {
  return cursor->tool;
}

// The tool's slot (+4040, tool). The scene control garden, the slot machine, the support garden and the watering can.
Ptr<cursorTool_s>* cursorInstGetToolSlot(cursorInst_s* cursor) {
  return &cursor->tool;
}

// The tool's type (+4040, its +4), -1 without a tool. The support actor.
int32_t cursorInstGetToolType(const cursorInst_s* cursor) {
  const cursorTool_s* tool = cursor->tool;
  return tool != nullptr ? tool->type : -1;
}

// The tool kind asked for (+4052, nextKind), which the shop's exit clears. The scene control garden.
uint32_t* cursorInstGetToolReopenKind(cursorInst_s* cursor) {
  return AsWord(&cursor->nextKind);
}

// The tool sub kind asked for (+4056, nextSub), which the shop's exit sets to reopen the tool. The scene control
// garden.
uint32_t* cursorInstGetToolReopen(cursorInst_s* cursor) {
  return AsWord(&cursor->nextSub);
}

// The tool (+4040) as the sub garden's A* data, whose +4 (the tool's type) it tests (a view of cursorTool_s). The sub
// garden.
const cursorAStarData_s* cursorInstGetAStarData(const cursorInst_s* cursor) {
  return reinterpret_cast<const cursorAStarData_s*>(cursor->tool.get());
}

// The crate it unpacks (+4164, crate). The crate.
avatarInst_s* cursorInstGetCrate(const cursorInst_s* cursor) {
  return cursor->crate;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorInst_s: its parameters and dead reckoning
// ---------------------------------------------------------------------------------------------------------------------

// The couch tether (+5008, params.tether), the reach that sizes the couch camera's focus. The pincam mind.
float cursorInstGetFocusReach(const cursorInst_s* cursor) {
  return cursor->params.tether;
}

// The couch cursor's pad user (+5016, params.user). The sub garden.
int8_t cursorInstGetUser(const cursorInst_s* cursor) {
  return cursor->params.user;
}

// The couch cursor's pad user (+5016, params.user). The ui competition lobby.
int8_t cursorInstGetPadByte(const cursorInst_s* cursor) {
  return cursor->params.user;
}

// The parameters' user data (+5020, params.userData), which the cursor avatar reads as the busy word. The cursor
// avatar.
int32_t cursorInstGetBusy(const cursorInst_s* cursor) {
  return cursor->params.userData;
}

// The dead reckoning's movement time (+5516, movementTime) as the size blend. The cursor avatar.
float cursorInstGetSizeBlend(const cursorInst_s* cursor) {
  return cursor->movementTime;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorMain_s: the scene's cursors
// ---------------------------------------------------------------------------------------------------------------------

// The box's main cursor (+20, main). The ui avatar and the ui competition lobby.
cursorInst_s* cursorMainGetFirstCursor(const cursorMain_s* cursors) {
  return cursors->main;
}

// The box's main cursor (+20, main). The support label.
cursorInst_s* cursorMainGetFirstCursor(cursorMain_s* cursors) {
  return cursors->main;
}

// The box's main cursor (+20, main). The support garden and the support shop.
cursorInst_s* cursorMainGetLocalCursor(const cursorMain_s* cursors) {
  return cursors->main;
}

// The box's couch cursor (+24, couch). The support garden and the support shop.
cursorInst_s* cursorMainGetSecondCursor(const cursorMain_s* cursors) {
  return cursors->couch;
}

// The box's couch cursor (+24, couch). The ui competition lobby.
cursorInst_s* cursorMainGetPartnerCursor(const cursorMain_s* cursors) {
  return cursors->couch;
}

// A player's cursor (+20 for player 0, +24 for player 1). The crate, the scene control garden and the money.
cursorInst_s* cursorMainGetPlayerCursor(cursorMain_s* cursors, uint32_t player) {
  return cursors->*kPlayerCursors[player];
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorControls_s (cursorController_s)
// ---------------------------------------------------------------------------------------------------------------------

// The controls' cursor (+4, cursor). The spade.
cursorInst_s* cursorControllerGetCursor(const cursorController_s* controller) {
  return controller->cursor;
}

// The controls' cursor (+4) as an object (the pincam reads its game id). The pincam mind.
obj::objInst_s* cursorControllerGetPlayer(const cursorController_s* controller) {
  cursorInst_s* cursor = controller->cursor;
  return cursor != nullptr ? &cursor->base.objInstance : nullptr;
}

// The control scheme (+12, type) as the controls' state. The spade.
int32_t cursorControllerGetState(const cursorController_s* controller) {
  return static_cast<int32_t>(controller->type);
}

// The control scheme (+12, type) as the player count (the couch schemes are 2 and 3). The pincam mind.
int32_t cursorControllerGetPlayerCount(const cursorController_s* controller) {
  return static_cast<int32_t>(controller->type);
}

// The second input's value (+48, inputs[1].value). The spade.
float cursorControllerGetValue(const cursorController_s* controller) {
  return controller->inputs[kCursorInputMoveB].value;
}

// The fourth input from its sensitivity (+80, inputs[3].sensitivity), as the camera's tilt axis. The pincam multiplies
// the words at +0, +8 and +12 of it (the sensitivity, the value and the scale) and never reads +4.
const float* cursorControllerGetTiltAxis(const cursorController_s* controller) {
  return &controller->inputs[kTiltInput].sensitivity;
}

// The fifth input from its sensitivity (+100, inputs[4].sensitivity), as the camera's zoom axis, read as the tilt axis
// is. The pincam mind.
const float* cursorControllerGetZoomAxis(const cursorController_s* controller) {
  return &controller->inputs[kZoomInput].sensitivity;
}

// The user of the controls' pad (+8, asked through the pad's function at +260). The spade.
uint32_t cursorControllerGetUser(cursorController_s* controller) {
  return pad::padInfoGetUser(controller->pad);
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorTarget_s and cursorTargetInfo_s
// ---------------------------------------------------------------------------------------------------------------------

// The target's cursor (+0, cursor). The spade.
cursorInst_s* cursorTargetGetHolder(const cursorTarget_s* target) {
  return target->cursor;
}

// The target's mode (+4, mode). The spade.
int32_t* cursorTargetMode(cursorTarget_s* target) {
  return &target->mode;
}

// The target's mode before (+8, previousMode). The spade.
int32_t* cursorTargetPrevMode(cursorTarget_s* target) {
  return &target->previousMode;
}

// The avatar the target holds (+12, info.avatar). The bag, the frontend and the spade.
avatarInst_s* cursorTargetGetAvatar(const cursorTarget_s* target) {
  return target->info.avatar;
}

// The target's candidates (+44, candidates). The spade.
cursorTargetList_s* cursorTargetGetList(const cursorTarget_s* target) {
  return target->candidates;
}

// The info's avatar (its +0, the target's +12; see cursorInstGetTargetInfo), null without an info. The pincam body.
avatarInst_s* cursorTargetInfoGetAvatar(const cursorTargetInfo_s* target) {
  return target != nullptr ? target->avatar.get() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorTool_s
// ---------------------------------------------------------------------------------------------------------------------

// The tool's cursor (+0, cursor). The bag, the packet and the trick stick.
cursorInst_s* cursorToolGetCursor(const cursorTool_s* tool) {
  return tool->cursor;
}

// The tool's cursor (+0, cursor) as its owner. The watering can.
cursorInst_s* cursorToolGetOwner(const cursorTool_s* tool) {
  return tool->cursor;
}

// The tool's type (+4, type) as its kind. The scene control garden (the slot machine declares it returning uint32_t,
// which cannot be defined beside this one).
int32_t cursorToolGetKind(const cursorTool_s* tool) {
  return tool->type;
}

// The tool's type (+4, type), the tool handed over untyped. The helper characters.
int32_t cursorToolGetType(const void* tool) {
  return ToolOf(tool)->type;
}

// The tool's avatar (+60, avatar). The bag, the packet, the spade, the trick stick and the watering can.
avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool) {
  return tool->avatar;
}

// The tool's level (+72, level) as its state. The scene control garden.
int32_t cursorToolGetState(const cursorTool_s* tool) {
  return tool->level;
}

// The tool's level (+72, level) as its extra. The slot machine.
uint32_t cursorToolGetExtra(const cursorTool_s* tool) {
  return static_cast<uint32_t>(tool->level);
}

// ---------------------------------------------------------------------------------------------------------------------
// cursorArea_s
// ---------------------------------------------------------------------------------------------------------------------

// The area's point count (+1000, count). The spade.
uint32_t cursorAreaGetVertexCount(const cursorArea_s* area) {
  return area->count;
}

// A point of the area (20 bytes each from +0, vertices). The spade.
cursorAreaVertex_s* cursorAreaGetVertex(cursorArea_s* area, uint32_t index) {
  return &area->vertices[index];
}

// A point's position (+0, pos). The spade.
const ml::mlVec* cursorAreaVertexGetPos(const cursorAreaVertex_s* vertex) {
  return &vertex->pos;
}

// Whether the points show as spades (+1004, showsSpades). The spade.
int32_t* cursorAreaShowsSpades(cursorArea_s* area) {
  return &area->showsSpades;
}

// The spade whose beams follow the points (+1012, target) written. The spade.
void cursorAreaSetSpade(cursorArea_s* area, avatarInst_s* spade) {
  area->target = spade;
}

// ---------------------------------------------------------------------------------------------------------------------
// The views
// ---------------------------------------------------------------------------------------------------------------------

// The display's avatar: the target's (+12, info.avatar). The pinata actor and the support shop.
avatarInst_s* cursorDisplayGetAvatar(const cursorDisplay_s* display) {
  return TargetOf(display)->info.avatar;
}

// The display's crate group: the tag the target looks for (+76, wantTag) set, with whether only that base tag will do
// (+80, wantExact) cleared, as the crate's storage writes both. The crate.
void cursorDisplaySetCrateGroup(cursorDisplay_s* display, int32_t group) {
  cursorTarget_s* target = TargetOf(display);
  target->wantTag = group;
  target->wantExact = 0;
}

// The control's actor: the camera's avatar (+0, avatar). The show.
avatarInst_s* cursorControlGetActor(cursorControl_s* control) {
  return reinterpret_cast<cursorCamera_s*>(control)->avatar;
}

// The A* data's +4: the tool's type (0 for the cursor tool). The sub garden.
uint32_t cursorAStarDataGetChanged(const cursorAStarData_s* data) {
  return static_cast<uint32_t>(ToolOf(data)->type);
}

// The task's kind: the tool's type (+4, type) of the tool the frontend reaches through the marker's cursor. The
// frontend.
int32_t cursorUiTaskGetKind(const cursorUiTask_s* task) {
  return ToolOf(task)->type;
}

// ---------------------------------------------------------------------------------------------------------------------
// Checks: the offsets the declaring modules name (32 bit pointer mode)
// ---------------------------------------------------------------------------------------------------------------------

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(cursorInst_s, base.objInstance._id.complete) == 20 && offsetof(cursorInst_s, base.objInstance._id.complete.key) == 22 && offsetof(cursorInst_s, base.objInstance._id.complete.save) == 24);
static_assert(offsetof(cursorInst_s, base.objInstance.tag) == 8 && offsetof(cursorInst_s, base.scene) == 108 && offsetof(cursorInst_s, playerKey) == 173);
static_assert(offsetof(cursorInst_s, camera) == 216 && offsetof(cursorInst_s, target) == 220 && offsetof(cursorInst_s, cookieCutter) == 1248);
static_assert(offsetof(cursorInst_s, targetAvatar) == 1264 && offsetof(cursorInst_s, lookAt) == 1268 && offsetof(cursorInst_s, busyCount) == 3660);
static_assert(offsetof(cursorInst_s, locks.talk) == 3696 && offsetof(cursorInst_s, locks.targetTalk) == 3724 && offsetof(cursorInst_s, locks.unknown_3728) == 3728);
static_assert(offsetof(cursorInst_s, locks.unknown_373C) == 3748 && offsetof(cursorInst_s, locks.unknown_3740) == 3752 && offsetof(cursorInst_s, locks.cameraLock) == 3756);
static_assert(offsetof(cursorInst_s, locks.screen) == 3760 && offsetof(cursorInst_s, locks.wateredAnimal) == 3768 && offsetof(cursorInst_s, locks.animal) == 3772);
static_assert(offsetof(cursorInst_s, locks.unknown_3776) == 3776 && offsetof(cursorInst_s, locks.unknown_3784) == 3784 && offsetof(cursorInst_s, locks.unknown_3800) == 3800);
static_assert(offsetof(cursorInst_s, locks.bag) == 3812 && offsetof(cursorInst_s, locks.unknown_3816) == 3816 && offsetof(cursorInst_s, playerSlot) == 3856);
static_assert(offsetof(cursorInst_s, help) == 3920 && offsetof(cursorInst_s, destination) == 3936 && offsetof(cursorInst_s, speedScale) == 4000);
static_assert(offsetof(cursorInst_s, turboRingScale) == 4032 && offsetof(cursorInst_s, boosted) == 4036 && offsetof(cursorInst_s, nextKind) == 4052 && offsetof(cursorInst_s, nextSub) == 4056);
static_assert(offsetof(cursorInst_s, params.tether) == 5008 && offsetof(cursorInst_s, params.user) == 5016 && offsetof(cursorInst_s, params.userData) == 5020);
static_assert(offsetof(cursorMain_s, couch) == 24 && offsetof(cursorControls_s, cursor) == 4 && offsetof(cursorControls_s, pad) == 8 && offsetof(cursorControls_s, type) == 12);
static_assert(offsetof(cursorControls_s, inputs[kCursorInputMoveB].value) == 48 && offsetof(cursorControls_s, inputs[kTiltInput].sensitivity) == 80 && offsetof(cursorControls_s, inputs[kZoomInput].sensitivity) == 100);
static_assert(offsetof(cursorTarget_s, info.avatar) == 12 && offsetof(cursorTarget_s, candidates) == 44 && offsetof(cursorTarget_s, wantTag) == 76 && offsetof(cursorTarget_s, wantExact) == 80);
static_assert(offsetof(cursorTool_s, type) == 4 && offsetof(cursorTool_s, level) == 72 && offsetof(cursorArea_s, showsSpades) == 1004 && offsetof(cursorArea_s, target) == 1012);
static_assert(offsetof(cursorCamera_s, avatar) == 0);
#endif

// The marker's first token (+224, its +36): the avatar whose juice holds what the cursor carries. Null without a marker.
avatarInst_s* cursorInstGetMarkerAvatar(const cursorInst_s* cursor) {
  return cursor->marker != nullptr ? cursor->marker->tokens[0].get() : nullptr;
}

}  // namespace detip::native::cursor
