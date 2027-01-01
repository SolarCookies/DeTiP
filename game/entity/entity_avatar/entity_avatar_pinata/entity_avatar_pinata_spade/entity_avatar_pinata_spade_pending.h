#pragma once

// entity_avatar_pinata_spade, native: what the spade's files call that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native. The spade part's pending
// header (included here) has what the two share.
//
// Declarations other pending headers already have are repeated word for word, each noting where. This header does not
// include entity_avatar_pending.h (see the spade part's pending header); the net sync file, which reads no scene,
// includes that one instead.
//
// Fields the original reads inline from structures that have no native layout yet (the cursor's above all) are
// declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"

namespace detip::native::cursor {

struct cursorInst_s;           // a player's cursor (stage 1 game/cursor)
struct cursorArea_s;           // the area a cursor marks out (+228 of the cursor)
struct cursorAreaVertex_s;     // a point of the area (20 bytes, its position first)
struct cursorMarker_s;         // the cursor's marker (+224)
struct cursorTarget_s;         // what the cursor targets (+220)
struct cursorTargetList_s;     // a target's list of candidates
struct cursorTool_s;           // the cursor's tool (+4040)
struct cursorControls_s;  // what drives a cursor (+212)
using cursorController_s = cursorControls_s;
struct cursorSurfaceMonitor_s; // the cursor's watch on the ground (+1244)

}  // namespace detip::native::cursor

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;
struct diggablesurfaceFinVertex_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

struct gardenHiddenItemsWorkspace_s;  // the garden's hidden items (gardenMain_s +2280)
using gardenHiddenItems_s = gardenHiddenItemsWorkspace_s;  // the name garden_types.h also gives it

struct gardenMain_s;          // a garden's main workspace (stage 1 game/garden)
struct gardenHiddenItemsItem_s;  // a hidden item (16 bytes, its position first)

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::cursor {

// The cursor's area (+228). Read inline. cursorAreaClear(area) (sub_822BFAF0): the area cleared. (As in
// support_pinata_animal_pending.h.)
cursorArea_s* cursorInstGetArea(cursorInst_s* cursor);
void cursorAreaClear(cursorArea_s* area);

// cursorMarkerGetActiveToken(marker) (sub_822DF958): the avatar the marker holds. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// A cursor's marker (+224), whether it is driven remotely (+1280) and its position (+3924). Read inline. (As in
// support_pinata_animal_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98). (As in support_pinata_animal_pending.h.)
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// cursorInstRunCallout(cursor, actor, callout, other) (sub_822C9ED0), and a cursor's session key (the byte at +172).
// (As in entity_body_pinata_animal_pending.h.)
void cursorInstRunCallout(cursorInst_s* cursor, avatar::avatarInst_s* actor, uint32_t callout, avatar::avatarInst_s* other);
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);

// The cursor's target (+220) and the avatar a target holds (+12). Read inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorTargetGetAvatar(const cursorTarget_s* target);

// cursorTargetListClear(list) (sub_822E5708). (As in scene_pinata_pending.h.)
void cursorTargetListClear(cursorTargetList_s* list);

// The count of holds on a cursor (+3832). (As in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor);

// A cursor's controller (+212). Read inline. (As in entity_mind_pincam_pending.h.)
cursorController_s* cursorInstGetController(const cursorInst_s* cursor);

// A cursor's fields the spade reads and writes inline: its object (+0, for its game id), its owner's box key (the byte
// at +173), its scene (+108), its help mode (+3920, nonzero while the help shows), the value its tool shows (+4000),
// its tool (+4040), its watch on the ground (+1244) and whether it holds a target (+3724, counted in its holds).
const obj::objInst_s* cursorInstAsObj(const cursorInst_s* cursor);
uint8_t cursorInstGetOwnerKey(const cursorInst_s* cursor);
app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor);
int32_t cursorInstGetHelpMode(const cursorInst_s* cursor);
float* cursorInstGetToolValue(cursorInst_s* cursor);
cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor);
cursorSurfaceMonitor_s* cursorInstGetSurfaceMonitor(const cursorInst_s* cursor);
int32_t* cursorInstGetTargetHeld(cursorInst_s* cursor);

// A target's fields written inline: the cursor holding it (+0, while its mode is 3), its mode (+4), the mode before
// (+8) and its list of candidates (+44).
cursorInst_s* cursorTargetGetHolder(const cursorTarget_s* target);
int32_t* cursorTargetMode(cursorTarget_s* target);
int32_t* cursorTargetPrevMode(cursorTarget_s* target);
cursorTargetList_s* cursorTargetGetList(const cursorTarget_s* target);

// cursorTargetSetMode(target, mode) (sub_822E73E0): the target's mode set.
uint32_t cursorTargetSetMode(cursorTarget_s* target, uint32_t mode);

// The tool's avatar (+60). Read inline.
avatar::avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool);

// cursorToolGetDefaultAppearance(tool, avatar, appearance) (sub_822EE8F8): the look of the tool's live colour copied
// out. cursorToolSpadeCanCutTrees(cursor) (sub_822ED168) and cursorToolSpadeAvatarHasBeenInserted(tool, avatar)
// (sub_822ECAB8).
void cursorToolGetDefaultAppearance(cursorTool_s* tool, avatar::avatarInst_s* avatar, cursorAppearance_s* appearance);
uint32_t cursorToolSpadeCanCutTrees(cursorInst_s* cursor);
void cursorToolSpadeAvatarHasBeenInserted(cursorTool_s* tool, avatar::avatarInst_s* avatar);

// cursor_meSetAppearanceForTarget(cursor, target) (sub_822C8C38): the cursor's look for what it targets.
void cursor_meSetAppearanceForTarget(cursorInst_s* cursor, avatar::avatarInst_s* target);

// The area's fields read and written inline: its point count (+1000), its points (20 bytes each from +0, a point's
// position first), whether its points show as spades (+1004) and the spade that shows them (+1012).
uint32_t cursorAreaGetVertexCount(const cursorArea_s* area);
cursorAreaVertex_s* cursorAreaGetVertex(cursorArea_s* area, uint32_t index);
const ml::mlVec* cursorAreaVertexGetPos(const cursorAreaVertex_s* vertex);
int32_t* cursorAreaShowsSpades(cursorArea_s* area);
void cursorAreaSetSpade(cursorArea_s* area, avatar::avatarInst_s* spade);

// cursorAreaGetSize(area, extra, measured) (sub_822C0940): the ground the area covers with the point extra added,
// *measured set once it was measured. cursorAreaPushVertex(area, pos, yaw) (sub_822BFB78) and cursorAreaPopVertex(area)
// (sub_822BFC08): a point added and the last taken off.
float cursorAreaGetSize(cursorArea_s* area, const ml::mlVec* extra, uint32_t* measured);
uint32_t cursorAreaPushVertex(cursorArea_s* area, const ml::mlVec* pos, float yaw);
uint32_t cursorAreaPopVertex(cursorArea_s* area);

// cursorAreaCreateVertexSpade(area, vertex) (sub_822C05E0) and cursorAreaRemoveVertexSpade(vertex) (sub_822C06D0): the
// spade a point shows as made and taken away. cursorAreaUpdateBeams(area) (sub_822C0058) and
// cursorAreaAvatarRemoved(area, avatar) (sub_822BFFE8).
uint32_t cursorAreaCreateVertexSpade(cursorArea_s* area, cursorAreaVertex_s* vertex);
void cursorAreaRemoveVertexSpade(cursorAreaVertex_s* vertex);
void cursorAreaUpdateBeams(cursorArea_s* area);
void cursorAreaAvatarRemoved(cursorArea_s* area, avatar::avatarInst_s* avatar);

// cursorAreaRasterizeAndApplyAction(area, scene, value, action, pos, rot, scale, kind, user) (sub_822BFC88): a cursor
// action applied over an area at a placement. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
void cursorAreaRasterizeAndApplyAction(const void* area, app::appScene_s* scene, float value, uint32_t action, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, uint32_t kind, uint32_t user);

// cursorSurfaceMonitor_meDoFullGrabAtPos(monitor, pos) (sub_822E4868): the ground under pos grabbed again.
void cursorSurfaceMonitor_meDoFullGrabAtPos(cursorSurfaceMonitor_s* monitor, const ml::mlVec* pos);

// The controller's fields the spade reads inline: its cursor (+4), its state (+12), its value (+48), and the user of
// the pad it reads (the function at +260 of the object at +8, called on that object).
cursorInst_s* cursorControllerGetCursor(const cursorController_s* controller);
int32_t cursorControllerGetState(const cursorController_s* controller);
float cursorControllerGetValue(const cursorController_s* controller);
uint32_t cursorControllerGetUser(cursorController_s* controller);

// cursorControlsGetDeltaValue(controls, input, value, scale) (sub_822C3168): an input's change this tick.
float cursorControlsGetDeltaValue(cursorController_s* controls, uint32_t input, float value, float scale);

// cursorNetSyncSendToolAction(cursor, action, target, pos, data, a, b) (sub_822E2F28): a tool action sent to the host;
// cursorNetSyncSendSpadePos(cursor) (sub_822E3EA8) and cursorNetSyncSendSpadeEvent(cursor) (sub_822E4048): the cursor's
// position and the spade's event sent to every member.
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatar::avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b);
void cursorNetSyncSendSpadePos(cursorInst_s* cursor);
void cursorNetSyncSendSpadeEvent(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::diggablesurface {

// diggableSurfaceLockVB(surface, index, out) (sub_82301AE8) and diggableSurfaceUnlockVB(surface, index) (sub_82301B70).
// (As in diggablesurface_pending.h.)
void diggableSurfaceLockVB(diggablesurfaceInst_s* surface, uint32_t index, diggablesurfaceFinVertex_s** out);
void diggableSurfaceUnlockVB(diggablesurfaceInst_s* surface, uint32_t index);

}  // namespace detip::native::diggablesurface

namespace detip::native::game {

// gameLiveSessionIsActive(session) (sub_824D7190). (As in support_pinata_garden_pending.h.)
int32_t gameLiveSessionIsActive(uint32_t session);

// The callback a character's line calls when it is answered: its context, a word and whether the user signed in. (As
// in entity_scenecontrol_pinata_garden_pending.h.)
using gameEventCallbackFunc = void (*)(void* context, uint32_t unused, uint32_t signedIn);

// gameEventSendCharacterFromTableWithArgs(character, line, a, avatar, b, c, callback, context, d, user) (sub_824CB3D0):
// a character's line said, its answer handed to the callback. (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t b, uint32_t c, gameEventCallbackFunc callback, void* context, uint32_t d, uint32_t user);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
// (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// The garden object its link at +1644 holds (an avatar of kind 23 whose +3712 is the diggable surface): the garden's
// diggable surface, null when the link is not the garden. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// The garden's hidden items (+2280), their list (+12 of them, null for none) and the radius a dig reaches them in
// (+16). Read inline.
gardenHiddenItems_s* gardenMainGetHiddenItems(gardenMain_s* garden);
const gardenHiddenItemsItem_s* gardenHiddenItemsGetItems(const gardenHiddenItems_s* hidden);
float gardenHiddenItemsGetDigRadius(const gardenHiddenItems_s* hidden);
const ml::mlVec* gardenHiddenItemsItemGetPos(const gardenHiddenItemsItem_s* items, int32_t index);

// gardenHiddenItemsTryDigNearest(garden, pos, radius, cursor) (sub_824DFC20): the hidden item nearest pos within the
// radius dug up for the cursor. meGetNearestHiddenItemIndex(hidden, pos, radius, distance) (sub_824DFE28): the nearest
// still hidden item's index (-1 for none) and its distance. gardenHiddenItemsDigInArea(garden, cursor, area)
// (sub_824DFD38): every hidden item inside the area dug up.
void gardenHiddenItemsTryDigNearest(gardenMain_s* garden, const ml::mlVec* pos, float radius, cursor::cursorInst_s* cursor);
int32_t meGetNearestHiddenItemIndex(const gardenHiddenItemsWorkspace_s* hidden, const ml::mlVec* pos, float radius, float* distance);
void gardenHiddenItemsDigInArea(gardenMain_s* garden, cursor::cursorInst_s* cursor, cursor::cursorArea_s* area);

}  // namespace detip::native::garden

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (As in
// entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::ml {

// mlNetVecIsNear(a, b, scene) (mlNetVecIsNear_822481E0): nonzero when the two positions pack to the same net sync
// position in the scene. (As in avatar_pending.h.)
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);

}  // namespace detip::native::ml

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else key unchanged. (As in bif_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::platform::online {

struct netPackInst_s;  // a net pack instance (game/avatar/avatar_pending.h lays it out)

// The spade's update pack (the pack instance at 0x83DBDA84, one entry, set up by stage 1 game_live_main): the mode an
// update carries.
netPackInst_s* netPackPinataGetSpadeUpdatePack();

}  // namespace detip::native::platform::online

namespace detip::native::player {

// playerInstGetFromKey(key) (sub_8223C0F8). (As in avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

// The tutorial flag of the player workspace (0x83DBED4C +48). (As in diggablesurface_pending.h.)
int32_t playerInstGetTutorialFlag();

}  // namespace detip::native::player

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::ui {

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0). (As in
// entity_body_pinata_pending.h.)
uint32_t uiTutorialGetReleased();

}  // namespace detip::native::ui
